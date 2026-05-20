/**
 * @file bootloader.c
 * @brief Bootloader 状态机与 TCP 网络通信协议实现
 */

#include "bootloader.h"
#include "flash_sim.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #define CLOSE_SOCKET(s) closesocket(s)
    typedef int socklen_t;
#else
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <unistd.h>
    #define CLOSE_SOCKET(s) close(s)
#endif

// 固件版本模拟
#define CURRENT_FIRMWARE_VERSION  100  // 代表 v1.0.0

uint32_t bootloader_pre_check(void) {
    ota_flag_t flag = {0};
    // 从物理 Flash 读取当前的标志位
    flash_sim_read(FLASH_ADDR_FLAG, (uint8_t*)&flag, sizeof(ota_flag_t));
printf("[DEBUG] 自检开始，读取状态: status=%d, current_part=%d, upgrade_part=%d\n", 
           flag.ota_status, flag.current_partition, flag.upgrade_partition);
    // ====================================================================
    // 场景一：当前处于新固件“尝试启动”阶段
    // ====================================================================
    if (flag.ota_status == OTA_STATE_TEST_BOOT) {
        printf("[DEBUG] TEST_BOOT 状态，current=%d, upgrade=%d\n",
               flag.current_partition, flag.upgrade_partition);

        // 如果当前运行分区不等于目标升级分区，则说明这是新固件的首次启动
        if (flag.current_partition != flag.upgrade_partition) {
            printf("[SYSTEM] 检测到新固件首次成功引导！正在自动确立固件有效性...\n");

            flag.current_partition = flag.upgrade_partition;
            flag.ota_status = OTA_STATE_IDLE;
            flash_sim_write(FLASH_ADDR_FLAG, (uint8_t*)&flag, sizeof(ota_flag_t));
            printf("[SYSTEM] 固件合法地位已确立，清除历史启动重试标记。\n");

            return (flag.current_partition == 0) ? FLASH_ADDR_APP_A : FLASH_ADDR_APP_B;
        }

        // 如果当前运行分区已经等于目标升级分区，并且仍然是 TEST_BOOT，
        // 说明新固件上次启动失败并未正确清除状态，需要回滚。
        printf("\n======================================================\n");
        printf("[!! ROLLBACK TRIGGERED !!] 检测到新固件启动失败！\n");
        printf("[ROLLBACK] 状态机正在强行回滚... 恢复至原分区。\n");
        printf("======================================================\n\n");

        flag.current_partition = 1 - flag.current_partition;
        flag.ota_status = OTA_STATE_IDLE;
        flag.upgrade_partition = flag.current_partition;
        flash_sim_write(FLASH_ADDR_FLAG, (uint8_t*)&flag, sizeof(ota_flag_t));
        return (flag.current_partition == 0) ? FLASH_ADDR_APP_A : FLASH_ADDR_APP_B;
    }

    // 场景二：正常的日常启动（IDLE 状态）
    if (flag.current_partition == 1) {
        return FLASH_ADDR_APP_B;
    } else {
        return FLASH_ADDR_APP_A;
    }
}

void start_ota_tcp_server(int port) {
#ifdef _WIN32
    WSADATA wsaData;
    WSAStartup(MAKEWORD(2, 2), &wsaData);
#endif

    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        printf("[NET ERROR] 无法创建 Socket\n");
        return;
    }

    // 允许地址复用
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));

    struct sockaddr_in address;
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(port);

    if (bind(server_fd, (struct sockaddr*)&address, sizeof(address)) < 0) {
        printf("[NET ERROR] 绑定端口 %d 失败\n", port);
        CLOSE_SOCKET(server_fd);
        return;
    }

    if (listen(server_fd, 3) < 0) {
        printf("[NET ERROR] 监听失败\n");
        CLOSE_SOCKET(server_fd);
        return;
    }

    printf("[NET] TCP OTA 服务端已启动，正在监听端口: %d ...\n", port);

    while (1) {
        struct sockaddr_in client_addr;
        socklen_t addr_len = sizeof(client_addr);
        int client_fd = accept(server_fd, (struct sockaddr*)&client_addr, &addr_len);
        if (client_fd < 0) continue;

        printf("[NET] 收到来自客户端（Python Streamlit）的连接。\n");

        char recv_buf[1024] = {0};
        int len = recv(client_fd, recv_buf, sizeof(recv_buf) - 1, 0);
        if (len <= 0) {
            CLOSE_SOCKET(client_fd);
            continue;
        }

        // 协议解析 1：检查版本号
        if (strncmp(recv_buf, CMD_CHECK_VERSION, strlen(CMD_CHECK_VERSION)) == 0) {
            ota_flag_t flag;
            flash_sim_read(FLASH_ADDR_FLAG, (uint8_t*)&flag, sizeof(ota_flag_t));
            
            char resp[128];
            sprintf(resp, "VERSION:%d|PARTITION:%s", 
                    CURRENT_FIRMWARE_VERSION, 
                    (flag.current_partition == 0) ? "APP_A" : "APP_B");
            send(client_fd, resp, strlen(resp), 0);
            printf("[NET] 响应版本检查: %s\n", resp);
        }
        // 协议解析 2：开始 OTA 下载固件
        else if (strncmp(recv_buf, CMD_OTA_START, strlen(CMD_OTA_START)) == 0) {
            ota_flag_t flag;
            flash_sim_read(FLASH_ADDR_FLAG, (uint8_t*)&flag, sizeof(ota_flag_t));

            // 解析客户端传来的固件参数。格式: CMD_START|size|md5
            uint32_t fw_size = 0;
            char fw_md5[33] = {0};
            sscanf(recv_buf, "CMD_START|%u|%32s", &fw_size, fw_md5);

            // 决定升级写入哪个备份分区 (A/B 对调)
            uint8_t target_part = (flag.current_partition == 0) ? 1 : 0;
            uint32_t target_addr = (target_part == 0) ? FLASH_ADDR_APP_A : FLASH_ADDR_APP_B;

            printf("[OTA] 准备接收新固件：大小=%u 字节, 预期MD5=%s, 写入分区=%s\n", 
                   fw_size, fw_md5, (target_part == 0) ? "APP_A" : "APP_B");

            // 更新 Flag 状态为下载中
            flag.ota_status = OTA_STATE_DOWNLOADING;
            flag.firmware_size = fw_size;
            strcpy(flag.expected_md5, fw_md5);
            flag.upgrade_partition = target_part;
            flash_sim_write(FLASH_ADDR_FLAG, (uint8_t*)&flag, sizeof(ota_flag_t));

            // 回应客户端确认接收
            send(client_fd, "READY", 5, 0);

            // 循环接收固件流数据并写入 Flash
            uint32_t bytes_received = 0;
            uint8_t data_buf[1024];
            while (bytes_received < fw_size) {
                int r_len = recv(client_fd, (char*)data_buf, sizeof(data_buf), 0);
                if (r_len <= 0) break;

                // 写入对应的物理 Flash 地址
                flash_sim_write(target_addr + bytes_received, data_buf, r_len);
                bytes_received += r_len;
            }

            printf("[OTA] 固件数据接收并写入完毕，共 %u 字节。准备进入校验与模拟重启...\n", bytes_received);

            // 模拟设备重启跳转逻辑
            flag.ota_status = OTA_STATE_TEST_BOOT;          // 标记为“尝试启动新固件”
            //flag.current_partition = flag.upgrade_partition; // 强行切换运行分区指针
            //flash_sim_write(FLASH_ADDR_FLAG, (uint8_t*)&flag, sizeof(ota_flag_t));
            flag.upgrade_partition = target_part;           // 确立目标升级到 APP B (1)
            flash_sim_write(FLASH_ADDR_FLAG, (uint8_t*)&flag, sizeof(ota_flag_t));
            send(client_fd, "REBOOT_ING", 10, 0);
            CLOSE_SOCKET(client_fd);
            CLOSE_SOCKET(server_fd);
            
            printf("[SYSTEM] 模拟设备硬件重启中...\n\n");
#ifdef _WIN32
            WSACleanup();
#endif
            return; // 退出当前进程，完美仿真固件重启！
        }
        // 协议解析 3：故意注入的测试崩溃指令
        else if (strncmp(recv_buf, CMD_SIM_ERROR, strlen(CMD_SIM_ERROR)) == 0) {
            printf("[WARN] !!! 收到客户端发来的崩溃注入指令 !!!\n");
            
            // 1. 响应网页端，告知注入成功
            send(client_fd, "CRASH_OK", 8, 0);
            CLOSE_SOCKET(client_fd);
            CLOSE_SOCKET(server_fd);

            printf("[SYSTEM] 正在向仿真 Flash 构造并写入脏状态结构体...\n");

            ota_flag_t current_flag = {0};
            flash_sim_read(FLASH_ADDR_FLAG, (uint8_t *)&current_flag, sizeof(ota_flag_t));

            // 模拟“新固件启动失败，标记为测试启动态且当前分区为目标升级分区”。
            // 这样仅当下一次上电进入 OTA_STATE_TEST_BOOT 时才会触发回滚。
            ota_flag_t dirty_flag = current_flag;
            dirty_flag.ota_status = OTA_STATE_TEST_BOOT;
            dirty_flag.current_partition = dirty_flag.upgrade_partition;

            flash_sim_write(FLASH_ADDR_FLAG, (const uint8_t *)&dirty_flag, sizeof(ota_flag_t));
            printf("[SUCCESS] 故障状态已成功锁死在 Flash 中！\n");

            printf("[SYSTEM] 设备程序异常崩溃（未正常清除Flag），即将引发下一次上电回滚。\n");
            
            // 4. 当场退出进程
            exit(1); 
        }

        CLOSE_SOCKET(client_fd);
    }
}
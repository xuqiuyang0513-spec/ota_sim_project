/**
 * @file main.c
 * @brief 服务端主入口：融合 Bootloader 状态检查与 OTA 业务
 */

#include "flash_sim.h"
#include "bootloader.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void) {
    printf("==================================================\n");
    printf("      智能硬件双分区 OTA 升级模拟受控端 (C语言)   \n");
    printf("==================================================\n");

    // 1. 初始化模拟 Flash 文件底座
    if (flash_sim_init() != FLASH_OK) {
        printf("[FATAL] 初始化模拟 Flash 失败！\n");
        return -1;
    }

    // 2. 运行 Bootloader 上电自检状态机，确定要跳转的 APP 地址
    // 💡 提示：所有的正常启动清洗逻辑、异常注入回滚判决，均已在此函数内部安全执行
    uint32_t run_address = bootloader_pre_check();

    // 3. 打印当前的分区引导状态
    if (run_address == FLASH_ADDR_APP_A) {
        printf("[SYSTEM] >>> 成功跳转核心向量！当前正在运行: [ APP A ] 分区 <<<\n");
    } else {
        printf("[SYSTEM] >>> 成功跳转核心向量！当前正在运行: [ APP B ] 分区 <<<\n");
    }

    // 4. 运行系统主循环，开启 TCP 网络监听，等待 Python 客户端连接
    // 监听 8080 端口
    start_ota_tcp_server(8080); 

    return 0;
}
/**
 * @file bootloader.h
 * @brief Bootloader 状态机与 OTA 协议定义
 */

#ifndef BOOTLOADER_H
#define BOOTLOADER_H

#include <stdint.h>

/* --- OTA 状态枚举 --- */
typedef enum {
    OTA_STATE_IDLE = 0,       // 正常状态
    OTA_STATE_DOWNLOADING,    // 固件下载中
    OTA_STATE_VERIFYING,      // 固件校验中
    OTA_STATE_TEST_BOOT,      // 新固件尝试启动中
    OTA_STATE_ROLLBACK        // 触发回滚
} ota_state_t;

/* --- Flag 区固化结构体 (精确对应) --- */
typedef struct {
    uint8_t  current_partition; // 当前运行的分区：0 - APP A, 1 - APP B
    uint8_t  upgrade_partition; // 准备升级的目标分区：0 - APP A, 1 - APP B
    uint8_t  ota_status;        // 对应 ota_state_t
    uint32_t src_version;       // 升级前版本号 (如 100 代表 v1.0.0)
    uint32_t target_version;    // 升级目标版本号
    uint32_t firmware_size;     // 固件大小
    char     expected_md5[33];  // 客户端传过来的 MD5 校验值
} __attribute__((packed)) ota_flag_t;

/* --- TCP 通信协议命令集 --- */
#define CMD_CHECK_VERSION   "CMD_CHECK"
#define CMD_OTA_START       "CMD_START"
#define CMD_FIRMWARE_DATA   "CMD_DATA"
#define CMD_SIM_ERROR       "CMD_SIM_ERR" // 客户端故意注入的崩溃指令

/**
 * @brief 执行 Bootloader 的启动检查逻辑
 */
uint32_t bootloader_pre_check(void);

/**
 * @brief 启动 TCP 服务器，进入受控 OTA 状态
 */
void start_ota_tcp_server(int port);

#endif /* BOOTLOADER_H */
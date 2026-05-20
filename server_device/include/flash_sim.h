/**
 * @file flash_sim.h
 * @brief 模拟嵌入式 Flash 存储模块头文件
 * @note 适用于 24小时 OTA 双分区升级仿真项目
 */

#ifndef FLASH_SIM_H
#define FLASH_SIM_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

/* --- Flash 基础配置 --- */
#define FLASH_SIZE_TOTAL        (1024 * 1024)       // 总大小 1MB
#define FLASH_FILENAME          "flash.bin"         // 模拟存储文件名

/* --- Flash 分区绝对起始地址与大小定义 --- */
#define FLASH_ADDR_BOOTLOADER   0x00000000          // Bootloader区起始地址
#define FLASH_SIZE_BOOTLOADER   (64 * 1024)         // 64 KB

#define FLASH_ADDR_FLAG         (FLASH_ADDR_BOOTLOADER + FLASH_SIZE_BOOTLOADER) // Flag区起始地址 (0x00010000)
#define FLASH_SIZE_FLAG         (4 * 1024)          // 4 KB

#define FLASH_ADDR_APP_A        (FLASH_ADDR_FLAG + FLASH_SIZE_FLAG)             // APP A区起始地址 (0x00011000)
#define FLASH_SIZE_APP_A        (256 * 1024)        // 256 KB

#define FLASH_ADDR_APP_B        (FLASH_ADDR_APP_A + FLASH_SIZE_APP_A)           // APP B区起始地址 (0x00051000)
#define FLASH_SIZE_APP_B        (256 * 1024)        // 256 KB

/* --- 剩余未分配空间 (保留区) --- */
#define FLASH_ADDR_RESERVED     (FLASH_ADDR_APP_B + FLASH_SIZE_APP_B)
#define FLASH_SIZE_RESERVED     (FLASH_SIZE_TOTAL - FLASH_SIZE_BOOTLOADER - FLASH_SIZE_FLAG - FLASH_SIZE_APP_A - FLASH_SIZE_APP_B)

/* --- 状态码定义 --- */
typedef enum {
    FLASH_OK = 0,
    FLASH_ERR_INIT,
    FLASH_ERR_ADDR_OUT_OF_BOUND,
    FLASH_ERR_SIZE_OUT_OF_BOUND,
    FLASH_ERR_READ_FAIL,
    FLASH_ERR_WRITE_FAIL
} flash_status_t;

/**
 * @brief 初始化模拟 Flash 文件
 * @details 如果 flash.bin 文件不存在，将自动创建并用 0xFF 填充（模拟物理 Flash 擦除状态）
 * 如果文件已存在且大小正常，则直接加载，不破坏原有数据。
 * @return flash_status_t 状态码
 */
flash_status_t flash_sim_init(void);

/**
 * @brief 从模拟 Flash 的绝对地址读取数据
 * @param[in]  addr   绝对起始地址 (0 ~ FLASH_SIZE_TOTAL - 1)
 * @param[out] buffer 用于存放读取数据的缓冲区指针
 * @param[in]  size   要读取的字节数
 * @return flash_status_t 状态码
 */
flash_status_t flash_sim_read(uint32_t addr, uint8_t *buffer, uint32_t size);

/**
 * @brief 向模拟 Flash 的绝对地址写入数据
 * @note 本仿真模块为了简化开发，直接覆盖写入。
 * @param[in]  addr   绝对起始地址 (0 ~ FLASH_SIZE_TOTAL - 1)
 * @param[in]  buffer 指向待写入数据的缓冲区指针
 * @param[in]  size   要写入的字节数
 * @return flash_status_t 状态码
 */
flash_status_t flash_sim_write(uint32_t addr, const uint8_t *buffer, uint32_t size);

/**
 * @brief 辅助函数：检测绝对地址当前所在的物理分区
 * @param[in] addr 绝对地址
 * @return const char* 分区名称字符串
 */
const char* flash_get_partition_name(uint32_t addr);

#endif /* FLASH_SIM_H */
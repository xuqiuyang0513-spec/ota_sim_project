/**
 * @file flash_sim.c
 * @brief 模拟嵌入式 Flash 存储模块实现文件
 */

#include "flash_sim.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/**
 * @brief 内部安全边界检查函数
 * @return true 越界或溢出, false 合法
 */
static bool is_address_invalid(uint32_t addr, uint32_t size) {
    // 检查地址 + 大小是否发生 32位整数溢出，或者超出了 Flash 的最大限制
    if ((uint64_t)addr + size > FLASH_SIZE_TOTAL) {
        return true;
    }
    return false;
}

flash_status_t flash_sim_init(void) {
    FILE *fp = fopen(FLASH_FILENAME, "rb");
    
    // 如果文件存在，检查其大小是否符合 1MB
    if (fp != NULL) {
        fseek(fp, 0, SEEK_END);
        long size = ftell(fp);
        fclose(fp);
        
        if (size == FLASH_SIZE_TOTAL) {
            printf("[FLASH] 检测到现有的模拟 Flash 文件, 大小正常 (1MB).\n");
            return FLASH_OK;
        }
        printf("[FLASH] 现有的 Flash 文件损坏或大小不匹配 (%ld 字节), 将重新创建...\n", size);
    }

    // 文件不存在或大小不对，创建并初始化为 0xFF
    fp = fopen(FLASH_FILENAME, "wb");
    if (fp == NULL) {
        perror("[FLASH ERROR] 无法创建模拟 Flash 文件");
        return FLASH_ERR_INIT;
    }

    // 动态分配 1MB 缓冲区并初始化为 0xFF (模拟出厂擦除状态)
    uint8_t *init_buf = (uint8_t *)malloc(FLASH_SIZE_TOTAL);
    if (init_buf == NULL) {
        fclose(fp);
        return FLASH_ERR_INIT;
    }
    memset(init_buf, 0xFF, FLASH_SIZE_TOTAL);

    // 写入文件
    size_t written = fwrite(init_buf, 1, FLASH_SIZE_TOTAL, fp);
    free(init_buf);
    fclose(fp);

    if (written != FLASH_SIZE_TOTAL) {
        printf("[FLASH ERROR] 初始化文件写入未完成.\n");
        return FLASH_ERR_INIT;
    }

    printf("[FLASH] 成功初始化 1MB 模拟 Flash 文件 (%s), 所有扇区已擦除(0xFF).\n", FLASH_FILENAME);
    return FLASH_OK;
}

flash_status_t flash_sim_read(uint32_t addr, uint8_t *buffer, uint32_t size) {
    if (buffer == NULL || size == 0) {
        return FLASH_OK; 
    }

    // 安全边界检查
    if (is_address_invalid(addr, size)) {
        printf("[FLASH ERROR] 读取越界! 尝试访问地址: 0x%08X, 大小: %u 字节\n", addr, size);
        return FLASH_ERR_ADDR_OUT_OF_BOUND;
    }

    FILE *fp = fopen(FLASH_FILENAME, "rb");
    if (fp == NULL) {
        return FLASH_ERR_READ_FAIL;
    }

    // 定位到文件的绝对偏移量
    if (fseek(fp, addr, SEEK_SET) != 0) {
        fclose(fp);
        return FLASH_ERR_READ_FAIL;
    }

    // 从二进制文件中读取
    size_t read_bytes = fread(buffer, 1, size, fp);
    fclose(fp);

    if (read_bytes != size) {
        printf("[FLASH ERROR] 期望读取 %u 字节，实际读取 %zu 字节.\n", size, read_bytes);
        return FLASH_ERR_READ_FAIL;
    }

    return FLASH_OK;
}

flash_status_t flash_sim_write(uint32_t addr, const uint8_t *buffer, uint32_t size) {
    if (buffer == NULL || size == 0) {
        return FLASH_OK;
    }

    // 安全边界检查
    if (is_address_invalid(addr, size)) {
        printf("[FLASH ERROR] 写入越界! 目标地址: 0x%08X, 大小: %u 字节\n", addr, size);
        return FLASH_ERR_ADDR_OUT_OF_BOUND;
    }

    // 使用 "r+b" 模式打开，允许在文件任意位置覆盖写入且不破坏其余数据
    FILE *fp = fopen(FLASH_FILENAME, "r+b");
    if (fp == NULL) {
        printf("[FLASH WARN] 找不到 Flash 文件，尝试重新初始化...\n");
        if (flash_sim_init() != FLASH_OK) {
            return FLASH_ERR_WRITE_FAIL;
        }
        fp = fopen(FLASH_FILENAME, "r+b");
        if (fp == NULL) return FLASH_ERR_WRITE_FAIL;
    }

    // 定位到绝对偏移量
    if (fseek(fp, addr, SEEK_SET) != 0) {
        fclose(fp);
        return FLASH_ERR_WRITE_FAIL;
    }

    // 写入数据
    size_t written_bytes = fwrite(buffer, 1, size, fp);
    fclose(fp);

    if (written_bytes != size) {
        printf("[FLASH ERROR] 期望写入 %u 字节，实际写入 %zu 字节.\n", size, written_bytes);
        return FLASH_ERR_WRITE_FAIL;
    }

    return FLASH_OK;
}

const char* flash_get_partition_name(uint32_t addr) {
    if (addr < FLASH_SIZE_BOOTLOADER) {
        return "BOOTLOADER";
    } else if (addr < FLASH_ADDR_APP_A) {
        return "FLAG";
    } else if (addr < FLASH_ADDR_APP_B) {
        return "APP_A";
    } else if (addr < FLASH_ADDR_RESERVED) {
        return "APP_B";
    } else if (addr < FLASH_SIZE_TOTAL) {
        return "RESERVED (未分配区)";
    }
    return "UNKNOWN_OUT_OF_BOUNDS";
}
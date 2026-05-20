# 编译器设置
CC = gcc
CFLAGS = -Wall -Wextra -g -I./include

# 目录定义
SRC_DIR = src
INC_DIR = include
OBJ_DIR = obj
BIN_DIR = bin

# 目标可执行文件名
TARGET = $(BIN_DIR)/ota_server

# 自动获取所有的 .c 源文件
SRCS = $(wildcard $(SRC_DIR)/*.c)
# 将 .c 文件映射为 .o 对象文件
OBJS = $(patsubst $(SRC_DIR)/%.c, $(OBJ_DIR)/%.o, $(SRCS))

# 默认伪目标：编译整个项目
all: $(TARGET)

# 链接阶段：将所有 .o 文件生成最终的二进制可执行文件
$(TARGET): $(OBJS)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $^ -o $@
	@echo "[SUCCESS] 编译成功！可执行文件位于: $(TARGET)"

# 编译阶段：将每个 .c 文件单独编译为 .o 文件
$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c
	@mkdir -p $(OBJ_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

# 清理伪目标：删除编译生成的文件
clean:
	rm -rf $(OBJ_DIR) $(BIN_DIR)
	@echo "[CLEAN] 清理完成！"

.PHONY: all clean
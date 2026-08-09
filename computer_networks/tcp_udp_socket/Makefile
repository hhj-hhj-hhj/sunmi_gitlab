CC       := gcc
CPPFLAGS := -Isrc/common
CFLAGS   := -std=gnu11 -Wall -Wextra
LDLIBS   := -lpthread

SRC_DIR   := src
BUILD_DIR := build
BIN_DIR   := bin

# 源码分散在 src 的各子目录中，由 vpath 负责查找
vpath %.c $(SRC_DIR)/common $(SRC_DIR)/tcp $(SRC_DIR)/udp $(SRC_DIR)/tools

BINS := tcp_server_thread tcp_server_process tcp_client \
        udp_server_thread udp_server_process udp_client stress_client

TARGETS := $(addprefix $(BIN_DIR)/,$(BINS))

all: $(TARGETS)

# 链接
$(TARGETS): $(BIN_DIR)/%: $(BUILD_DIR)/%.o $(BUILD_DIR)/common.o | $(BIN_DIR)
	$(CC) -o $@ $^ $(LDLIBS)

# 编译
$(BUILD_DIR)/%.o: %.c $(SRC_DIR)/common/common.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(BUILD_DIR) $(BIN_DIR):
	mkdir -p $@

clean:
	rm -rf $(BUILD_DIR) $(BIN_DIR)

.PHONY: all clean

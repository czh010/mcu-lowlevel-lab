# 51 单片机按键 + 多级菜单工程（SDCC）
#
# 用法：
#   make        # 生成 build/key_menu.ihx（Intel HEX）
#   make hex    # 额外生成 build/key_menu.hex（部分烧录器只认 .hex 后缀）
#   make clean
#
# Keil C51 用户：新建工程，把这些 .c 加入工程，晶振填 11.0592MHz，
#                勾选 "Create HEX File"，不需要本 Makefile。

SDCC      ?= sdcc
BUILD     := build
TARGET    := $(BUILD)/key_menu
SRCS      := src/main.c src/key.c src/menu.c src/lcd1602.c src/timer.c

# --model-small：变量默认放内部 RAM，不足时溢出到 XDATA
# --iram-size/--xram-size 与 STC89C52（256B RAM / 512B XRAM）匹配
CFLAGS := -mmcs51 --model-small \
          --iram-size 256 --xram-size 512 --code-size 8192 \
          --std-c99 -I src

.PHONY: all hex clean

all: $(TARGET).ihx

$(TARGET).ihx: $(SRCS) src/mcu.h src/key.h src/menu.h src/lcd1602.h src/timer.h
	@mkdir -p $(BUILD)
	$(SDCC) $(CFLAGS) -o $@ $(SRCS)
	@echo "--- size ---"
	@grep -E "ROM/EPROM|Data" $(TARGET).mem 2>/dev/null || true

hex: $(TARGET).ihx
	packihx $(TARGET).ihx > $(TARGET).hex
	@echo "generated $(TARGET).hex"

clean:
	rm -rf $(BUILD)

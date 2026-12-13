# 单片机底层逻辑验证库

把"按键、菜单、外设、通信"这些反复用到却最容易写乱的底层逻辑，抽成可独立编译、可单板复现的两个验证工程：**51 按键状态机 + 多级菜单**（无 RTOS，纯前后台）与 **STM32 HAL + DMA 串口**（不定长收包 + CRC 组帧）。

---

## 效果演示

> 占位图待替换为真实拍摄/截图，覆盖同名文件即可。

![51 菜单与 STM32 回环测试](./docs/demo_log.png)

```text
# 待补充：LCD1602 菜单实际显示效果（三层导航 + 参数调节态）
# 待补充：串口助手里 STM32 心跳帧与 ACK 的收发截图
# 待补充：示波器/逻辑分析仪抓到的 USART1 波形（可选加分项）
```

---

## 1. 项目简介与核心功能

解决的问题：底层交互逻辑往往"能用但不可维护"——按键用 `delay` 消抖导致整机卡顿，菜单用一堆 `switch/goto` 堆出来改一次就崩，串口用中断逐字节收导致高波特率丢数据。本仓库用两个最小工程把这三类问题固化成可复用的写法。

**A. 51 按键 + 多级菜单（`51-key-menu/`）**

- 三键输入的**五态状态机**：消抖（30ms 计数确认）→ 短按 / 长按（800ms）/ 连发（100ms 周期）
- **完全非阻塞**：主循环按 10ms 节拍调度，`delay` 只出现在 LCD 时序里
- **数据驱动的多级菜单**：菜单树用 `const` 表描述，支持三层嵌套、环形滚动、参数编辑（步进/上下限）
- LCD1602 四线驱动，指令/数据分离，按控制器时序留足等待

**B. STM32 HAL + DMA 串口（`stm32-hal-dma-uart/`）**

- `HAL_UARTEx_ReceiveToIdle_DMA` **空闲中断不定长收包**，DMA 缓冲与软件环形队列分离
- 定长帧协议：`0xAA 0x55 | LEN | PAYLOAD | CRC8(Dallas)`，含同步头滑动重同步
- DMA 发送（通道 4）+ 中断接收（通道 5），主循环解析，缩短中断停留时间
- 错误分类统计：`crc_errors / len_errors / overflows`，便于现场判断是干扰、丢包还是协议不匹配

## 2. 系统架构与模块划分

### A. 51 工程：前后台结构

```
主循环（前后台调度）
├── 10ms 节拍 ──> key_scan() ──> menu_handle_key() ──> menu_render()
│                    │                                      │
│                    └ 五态消抖/长短按                      └ lcd_puts_at()
└── 参数节拍 ──> LED 闪烁（周期由菜单参数 s_blink_ms 控制）

中断层  Timer0(1ms) ──> g_tick_ms++      （只做计数，不做业务）

硬件层  P3.2/3/4 按键   P0+P2 LCD1602   P1.0 LED   @11.0592MHz
```

分层约束：`key.c` 不知道菜单存在，`menu.c` 不知道按键电平，`main.c` 只做装配与节拍调度。

### B. STM32 工程：数据流

```
USART1_RX ──DMA1_Ch5──> s_rx_dma_buf(128B)
                            │ IDLE 中断 / 全满
                            ▼
              HAL_UARTEx_RxEventCallback
                            │ 逐字节搬移
                            ▼
                  s_ring(512B，head/tail)
                            │ 主循环 usart_poll_parse()
                            ▼
              找同步头 → 校验长度 → 校验 CRC8
                            │ 合法
                            ▼
                   app_on_frame() → ACK + 翻灯
USART1_TX <──HAL_UART_Transmit_DMA(Ch4)── 应用帧（心跳 500ms）
```

## 3. 软硬件环境与依赖

| 项目 | 51 工程 | STM32 工程 |
| --- | --- | --- |
| 主控 | STC89C52RC / AT89S52 | STM32F103C8T6（Blue Pill） |
| 时钟 | 11.0592MHz 晶振 | HSE 8MHz → PLL×9 → 72MHz |
| 编译 | SDCC 4.2+（或 Keil C51） | arm-none-eabi-gcc 10+、CMake 3.20+ |
| SDK | 无（直接操作 SFR） | STM32CubeF1（HAL 驱动 + CMSIS） |
| 外设 | LCD1602、3 按键、LED | USART1（PA9/PA10）、PC13 LED、DMA1 |
| 烧录 | STC-ISP（串口）/ USBasp | ST-Link V2 + OpenOCD / STM32CubeProgrammer |
| 调试 | 串口打点 + 逻辑分析仪 | SWD 断点、`-Og` 单步、HardFault 现场变量 |

依赖安装：

```bash
# 51
sudo apt install sdcc
# STM32
sudo apt install gcc-arm-none-eabi cmake ninja-build
git clone --depth 1 https://github.com/STMicroelectronics/STM32CubeF1 \
          stm32-hal-dma-uart/third_party/STM32CubeF1
```

## 4. 目录结构说明

```
mcu-lowlevel-lab/
├── 51-key-menu/
│   ├── Makefile                 # SDCC 构建，产物 build/key_menu.ihx / .hex
│   └── src/
│       ├── mcu.h                # SDCC / Keil 编译器适配 + 引脚宏
│       ├── main.c               # 装配与节拍调度，菜单表定义在此
│       ├── key.h / key.c        # 五态按键状态机（消抖/长按/连发）
│       ├── menu.h / menu.c      # 树形菜单引擎（索引栈导航 + 参数编辑）
│       ├── lcd1602.h / lcd1602.c# 4 位模式 LCD 驱动
│       └── timer.h / timer.c    # Timer0 1ms 节拍
├── stm32-hal-dma-uart/
│   ├── CMakeLists.txt           # 交叉编译 + 只挑用到的 HAL 模块
│   ├── STM32F103C8Tx_FLASH.ld   # 64KB Flash / 20KB RAM 链接脚本
│   └── Core/
│       ├── Inc/ main.h board.h usart.h dma.h
│       └── Src/ main.c usart.c dma.c stm32f1xx_it.c
└── docs/
    └── demo_log.png             # 演示占位图（待替换）
```

关键函数索引：

| 符号 | 位置 | 说明 |
| --- | --- | --- |
| `key_step()` | `key.c` | 单键状态机，输入"是否按下"，输出事件 |
| `menu_handle_key()` | `menu.c` | 导航 + 编辑态分发 |
| `int_to_str()` | `menu.c` | 手写整数转字符串，避免引入 printf |
| `usart_poll_parse()` | `usart.c` | 帧同步、长度校验、CRC 校验 |
| `HAL_UARTEx_RxEventCallback()` | `usart.c` | 空闲/全满事件入口，搬运并重挂 DMA |
| `HAL_UART_MspInit()` | `usart.c` | 时钟、GPIO、DMA 通道绑定（不依赖 .ioc） |

## 5. 编译、烧录与测试验证

### 5.1 51 工程

```bash
cd 51-key-menu
make          # 产物：build/key_menu.ihx
make hex      # 产物：build/key_menu.hex（STC-ISP 直接可用）
```

预期输出：

```text
sdcc -mmcs51 --model-small --iram-size 256 --xram-size 512 --code-size 8192 ...
--- size ---
ROM/EPROM/FLASH  0x0000 0x0B6E 2926
Data             0x0030 0x00A8  120
```

烧录：STC-ISP 选串口 + 型号 `STC89C52RC` + 晶振 `11.0592MHz`，打开 `key_menu.hex` 后冷启动下载。

验证步骤：

1. 上电后 LCD 第一行显示 `[Display]`，第二行显示 `<About`（环形滚动）；
2. 短按 DOWN 在 `Display` / `About` 间切换，长按 OK 进入 `Display` 子菜单；
3. 子菜单中短按 OK 进入调节态，第一行首尾出现 `*`，UP/DOWN 改值，LED 闪烁周期随之变化；
4. 长按 UP/DOWN 观察连发（每 100ms 一档），到 100/2000 边界停止。

### 5.2 STM32 工程

```bash
cd stm32-hal-dma-uart
cmake -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/arm-none-eabi.cmake
cmake --build build
```

> 没有 toolchain 文件时可直接指定编译器：
> `cmake -B build -DCMAKE_C_COMPILER=arm-none-eabi-gcc -DCMAKE_ASM_COMPILER=arm-none-eabi-gcc`

预期输出：

```text
[5/5] generate hex/bin and show size
   text    data     bss     dec     hex filename
   9132     108    1648   10888    2a88 stm32_dma_uart.elf
```

烧录（ST-Link + OpenOCD）：

```bash
openocd -f interface/stlink.cfg -f target/stm32f1x.cfg \
        -c "program build/stm32_dma_uart.elf verify reset exit"
```

联调验证（串口助手或 Python 脚本，115200 8N1）：

```text
# 设备上电后自发：
AA 55 00 08 5A 00 00 00 00 00 00 01 <CRC>     # 心跳帧，每 500ms 一条
# 上位机下发任意帧，设备回：
AA 55 00 03 'A' 'C' 'K' <CRC>
```

用 Python 快速验帧（可选）：

```python
import serial, binascii
s = serial.Serial('COM5', 115200, timeout=1)
data = s.read(64)
print(binascii.hexlify(data))          # 观察 0xAA55 同步头与 CRC 尾字节
```

### 5.3 台账式验收清单

| 编号 | 用例 | 预期 |
| --- | --- | --- |
| T1 | 按键抖动（示波器看 5ms 毛刺） | 不产生任何按键事件 |
| T2 | 100 次快速短按 | 事件数 = 100，无重复无丢帧 |
| T3 | 长按 3s 后松开 | 1 次 LONG + 约 22 次 REPEAT，无额外 SHORT |
| T4 | 连续发送 1KB 随机数据 | `crc_errors` 增加，`rx_frames` 不误增 |
| T5 | 拔插 RX 线做干扰测试 | `overflows` 有计数，程序不 HardFault |

## 6. 开发复盘与问题排查（Troubleshooting）

**① 状态机消抖：把"计数确认"塞进 10ms 节拍，而不是原地 delay**

第一版 `key_scan()` 里是 `if(key==0){delay_ms(20); if(key==0) return PRESSED;}`。表现是长按菜单时 LCD 明显卡顿、连发节奏随负载漂移——因为 `delay_ms` 把整个主循环按住了。改成"每个 10ms 节拍看一次电平，连续 3 拍为低才判定按下"（`KS_DEBOUNCE` 态），抖动期只增加计数不阻塞。代价是响应延迟从 20ms 变成最多 30ms，换来主循环恒定节拍。另一个坑是**释放抖动**：`KS_RELEASE` 态里如果又读到低电平必须回到 `KS_PRESSED` 而不是 `IDLE`，否则一次物理按键会被拆成两次短按（T2 用例就是抓这个）。

**② 长按与短按互斥：先判 LONG 还是先判释放**

早期逻辑是"松开时统一发 SHORT"，结果长按 1s 松手也会额外补一个 SHORT，菜单层级被多退一层。修正为：`KS_PRESSED` 计时到 `LONG_TICKS` 立即发 `KEY_EV_LONG` 并转入 `KS_REPEAT`，此后松开**不再发** SHORT；`KEY_EV_SHORT` 只在 `PRESSED → RELEASE` 的路径上产生。

**③ 菜单表放进 code 空间后函数指针跑飞**

为了省 RAM，最初把菜单表声明成 `const menu_node_t`（SDCC 会放进 code 空间）。运行时一进子菜单就复位——SDCC 的通用指针是 3 字节（含存储器类型），但从 code 空间取出的结构体成员指针会被当成 data 指针解释，`children` 和 `on_enter` 全部错位。最终把菜单表放在默认数据区（XDATA，约 120 字节），并在 README 里记录这条限制：**8051 上"表驱动 + 函数指针"必须显式区分 `__code` 与 `__xdata`，通用指针不能跨空间传递。**

**④ HAL_UARTEx 回调里忘记重挂 DMA，只收到第一帧**

现象很典型：上电收到 `boot ok`，之后一串数据后再无任何反应。原因是 `HAL_UARTEx_ReceiveToIdle_DMA` 是**一次性**的，回调结束后 DMA 通道已经关闭。修正为在 `HAL_UARTEx_RxEventCallback` 末尾重新挂起，并 `__HAL_DMA_DISABLE_IT(hdmarx, DMA_IT_HT)` 关掉半传输中断——本工程"空闲即一帧"，半满中断只会让回调进来一半数据、把一帧切成两段。

**⑤ DMA 缓冲直接当协议缓冲用，高波特率下丢帧**

最初直接在 DMA 缓冲上做帧解析，DMA 后台还在往里写，解析到一半 `size` 又变了，指针一交错就出现"半帧 + 半帧"。改成两层：DMA 缓冲区只表示"这一段时间收到的字节"，回调里立刻搬进软件环形队列（`s_ring`），解析只在主循环做，DMA 与解析器彻底解耦。环形队列满时丢**最新**字节并累加 `overflows`——比覆盖未处理数据更容易定位问题。

**⑥ MSP 初始化顺序：DMA 时钟没开就 LinkDMA**

先 `MX_USART1_UART_Init()` 后 `MX_DMA_Init()` 时，`HAL_UART_MspInit` 里的 `HAL_DMA_Init` 拿不到 DMA1 时钟，`HAL_UART_Init` 返回 `HAL_ERROR`，串口静默不工作（没有 HardFault，最难查）。修正为 `MX_DMA_Init()` 必须在串口初始化之前调用，已在 `main()` 中固定顺序并加注释。

## 7. 后续计划

- 51 工程增加 EEPROM(AT24C02) 保存菜单参数，验证掉电持久化
- STM32 工程接入 FreeRTOS，把 `usart_poll_parse()` 改为独立任务 + 队列通知
- 增加 Python 上位机脚本，自动跑 T1~T5 用例并输出报告
- 补 `docs/` 实物与波形截图

---

## License

MIT

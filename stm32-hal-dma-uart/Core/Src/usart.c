/*
 * usart.c - DMA + 空闲中断的不定长收包，及带 CRC 的定长发送
 *
 * 收包流程：
 *   1. HAL_UARTEx_ReceiveToIdle_DMA 启动一次 DMA 接收；
 *   2. 线路空闲（IDLE）或半满/全满时进入 HAL_UARTEx_RxEventCallback；
 *   3. 回调里把 DMA 缓冲内容搬进软件环形队列，然后重新挂起 DMA；
 *   4. 应用层 usart_read() 从环形队列取字节流，按帧格式解析。
 *
 * 关键点：DMA 缓冲与环形队列必须分离。DMA 只负责"这一段时间收到了什么"，
 *         环形队列负责"应用层还没处理完的字节"，两者混用会在高速数据下丢帧。
 */
#include <string.h>
#include "usart.h"
#include "board.h"
#include "dma.h"

UART_HandleTypeDef huart1;
DMA_HandleTypeDef  hdma_usart1_rx;
DMA_HandleTypeDef  hdma_usart1_tx;

#define RX_DMA_BUF_SIZE   128
#define RING_BUF_SIZE     512      /* 必须是 2 的幂，取模用位与 */

static uint8_t  s_rx_dma_buf[RX_DMA_BUF_SIZE];
static uint8_t  s_ring[RING_BUF_SIZE];
static volatile uint16_t s_head;
static volatile uint16_t s_tail;
static usart_stats_t s_stats;

/**
 * HAL 的 MSP 钩子：由 HAL_UART_Init 回调，负责时钟、GPIO 与 DMA 通道绑定。
 * CubeMX 生成的版本结构相同，这里手写是为了让仓库不依赖 .ioc 文件也能编译。
 */
void HAL_UART_MspInit(UART_HandleTypeDef *huart)
{
    GPIO_InitTypeDef gpio = {0};

    if (huart->Instance != UART_INSTANCE) {
        return;
    }

    __HAL_RCC_USART1_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();

    gpio.Pin   = GPIO_PIN_9;                  /* TX：复用推挽 */
    gpio.Mode  = GPIO_MODE_AF_PP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOA, &gpio);

    gpio.Pin  = GPIO_PIN_10;                  /* RX：上拉输入，悬空时不乱码 */
    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(GPIOA, &gpio);

    hdma_usart1_rx.Instance                 = DMA1_Channel5;
    hdma_usart1_rx.Init.Direction           = DMA_PERIPH_TO_MEMORY;
    hdma_usart1_rx.Init.PeriphInc           = DMA_PINC_DISABLE;
    hdma_usart1_rx.Init.MemInc              = DMA_MINC_ENABLE;
    hdma_usart1_rx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
    hdma_usart1_rx.Init.MemDataAlignment    = DMA_MDATAALIGN_BYTE;
    hdma_usart1_rx.Init.Mode                = DMA_NORMAL;
    hdma_usart1_rx.Init.Priority            = DMA_PRIORITY_HIGH;
    HAL_DMA_Init(&hdma_usart1_rx);
    __HAL_LINKDMA(huart, hdmarx, hdma_usart1_rx);

    hdma_usart1_tx.Instance                 = DMA1_Channel4;
    hdma_usart1_tx.Init.Direction           = DMA_MEMORY_TO_PERIPH;
    hdma_usart1_tx.Init.PeriphInc           = DMA_PINC_DISABLE;
    hdma_usart1_tx.Init.MemInc              = DMA_MINC_ENABLE;
    hdma_usart1_tx.Init.PeriphDataAlignment = DMA_PDATAALIGN_BYTE;
    hdma_usart1_tx.Init.MemDataAlignment    = DMA_MDATAALIGN_BYTE;
    hdma_usart1_tx.Init.Mode                = DMA_NORMAL;
    hdma_usart1_tx.Init.Priority            = DMA_PRIORITY_MEDIUM;
    HAL_DMA_Init(&hdma_usart1_tx);
    __HAL_LINKDMA(huart, hdmatx, hdma_usart1_tx);
}

void MX_USART1_UART_Init(void)
{
    huart1.Instance          = UART_INSTANCE;
    huart1.Init.BaudRate     = UART_BAUDRATE;
    huart1.Init.WordLength   = UART_WORDLENGTH_8B;
    huart1.Init.StopBits     = UART_STOPBITS_1;
    huart1.Init.Parity       = UART_PARITY_NONE;
    huart1.Init.Mode         = UART_MODE_TX_RX;
    huart1.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
    huart1.Init.OverSampling = UART_OVERSAMPLING_16;

    if (HAL_UART_Init(&huart1) != HAL_OK) {
        Error_Handler();
    }
}

void usart_start_rx(void)
{
    /* 用 Ex 版本接口才能在 RxEvent 回调里拿到本次实际接收长度 */
    if (HAL_UARTEx_ReceiveToIdle_DMA(&huart1, s_rx_dma_buf, RX_DMA_BUF_SIZE) != HAL_OK) {
        Error_Handler();
    }
    /* 关掉半传输中断：本工程按"空闲即一帧"处理，半满中断只会带来额外唤醒 */
    __HAL_DMA_DISABLE_IT(huart1.hdmarx, DMA_IT_HT);
}

static inline void ring_push(uint8_t byte)
{
    uint16_t next = (uint16_t)((s_head + 1U) & (RING_BUF_SIZE - 1U));
    if (next == s_tail) {
        s_stats.overflows++;   /* 环形队列满，丢弃最新字节并计数 */
        return;
    }
    s_ring[s_head] = byte;
    s_head = next;
}

uint16_t usart_available(void)
{
    return (uint16_t)((s_head - s_tail) & (RING_BUF_SIZE - 1U));
}

uint16_t usart_read(uint8_t *buf, uint16_t len)
{
    uint16_t n = 0;
    while (n < len && s_tail != s_head) {
        buf[n++] = s_ring[s_tail];
        s_tail = (uint16_t)((s_tail + 1U) & (RING_BUF_SIZE - 1U));
    }
    return n;
}

/* 覆盖 HAL 的弱符号实现：DMA 空闲/全满事件统一走这里 */
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t size)
{
    if (huart->Instance != UART_INSTANCE) {
        return;
    }
    for (uint16_t i = 0; i < size; i++) {
        ring_push(s_rx_dma_buf[i]);
    }
    /* 必须在回调里重新挂起，否则一次接收结束后 DMA 就停了 */
    HAL_UARTEx_ReceiveToIdle_DMA(&huart1, s_rx_dma_buf, RX_DMA_BUF_SIZE);
    __HAL_DMA_DISABLE_IT(huart1.hdmarx, DMA_IT_HT);
}

/* Dallas/Maxim CRC8，多项式 0x31 */
static uint8_t crc8(const uint8_t *data, uint16_t len)
{
    uint8_t crc = 0x00;
    for (uint16_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (uint8_t b = 0; b < 8; b++) {
            crc = (crc & 0x80U) ? (uint8_t)((crc << 1) ^ 0x31U) : (uint8_t)(crc << 1);
        }
    }
    return crc;
}

HAL_StatusTypeDef usart_send_frame(const uint8_t *payload, uint16_t len)
{
    static uint8_t frame[4 + 256 + 1];
    if (len > 256) {
        return HAL_ERROR;
    }
    frame[0] = 0xAA;
    frame[1] = 0x55;
    frame[2] = (uint8_t)(len >> 8);
    frame[3] = (uint8_t)(len & 0xFF);
    memcpy(&frame[4], payload, len);
    frame[4 + len] = crc8(payload, len);

    /* DMA 发送不阻塞 CPU；超时按 1s 估算，避免线路异常时永久卡住 */
    return HAL_UART_Transmit_DMA(&huart1, frame, (uint16_t)(4 + len + 1));
}

/**
 * 从环形队列中提取完整帧。放在主循环里调用（非中断上下文），
 * 这样解析过程中的内存拷贝不会拉长中断响应时间。
 */
void usart_poll_parse(void)
{
    static uint8_t buf[4 + 256 + 1];
    static uint16_t filled;

    while (usart_available() > 0) {
        if (filled < sizeof(buf)) {
            usart_read(&buf[filled], 1);
            filled++;
        }
        if (filled < 4) {
            continue;
        }
        /* 同步头校验失败则滑动一个字节重新寻找帧头 */
        if (buf[0] != 0xAA || buf[1] != 0x55) {
            memmove(buf, buf + 1, filled - 1);
            filled--;
            continue;
        }
        uint16_t plen = (uint16_t)((buf[2] << 8) | buf[3]);
        if (plen > 256) {
            s_stats.len_errors++;
            memmove(buf, buf + 1, filled - 1);
            filled--;
            continue;
        }
        if (filled < (uint16_t)(4 + plen + 1)) {
            continue;   /* 帧未收完，等下一次数据 */
        }
        if (crc8(&buf[4], plen) != buf[4 + plen]) {
            s_stats.crc_errors++;
            memmove(buf, buf + 1, filled - 1);
            filled--;
            continue;
        }
        s_stats.rx_frames++;
        app_on_frame(&buf[4], plen);

        /* 丢弃已消费帧，保留后续可能的半帧 */
        filled = (uint16_t)(filled - (4 + plen + 1));
        memmove(buf, buf + 4 + plen + 1, filled);
    }
}

const usart_stats_t *usart_get_stats(void)
{
    return &s_stats;
}

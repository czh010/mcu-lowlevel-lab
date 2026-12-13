/*
 * main.c - STM32F103C8T6 + HAL：DMA 串口收发验证
 *
 * 功能：
 *   1. 每 500ms 主动上报一帧心跳（计数 + 系统节拍）；
 *   2. 接收上位机下发的任意帧，收到后回 ACK 并翻转指示灯；
 *   3. 主循环打印（通过同一串口）链路统计，便于长时间跑批观察。
 *
 * 注意：本文件不包含 printf，避免半主机/重定向依赖；需要日志时用 send_text()。
 */
#include <string.h>

#include "main.h"
#include "board.h"
#include "dma.h"
#include "usart.h"

static void send_text(const char *s)
{
    usart_send_frame((const uint8_t *)s, (uint16_t)strlen(s));
}

void SystemClock_Config(void)
{
    RCC_OscInitTypeDef osc = {0};
    RCC_ClkInitTypeDef clk = {0};

    /* HSE 8MHz -> PLL x9 -> SYSCLK 72MHz（F103 的典型配置） */
    osc.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    osc.HSEState       = RCC_HSE_ON;
    osc.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
    osc.PLL.PLLState   = RCC_PLL_ON;
    osc.PLL.PLLSource  = RCC_PLLSOURCE_HSE;
    osc.PLL.PLLMUL     = RCC_PLL_MUL9;
    if (HAL_RCC_OscConfig(&osc) != HAL_OK) {
        Error_Handler();
    }

    clk.ClockType      = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
                         RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    clk.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
    clk.AHBCLKDivider  = RCC_SYSCLK_DIV1;
    clk.APB1CLKDivider = RCC_HCLK_DIV2;   /* APB1 上限 36MHz */
    clk.APB2CLKDivider = RCC_HCLK_DIV1;
    if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_2) != HAL_OK) {
        Error_Handler();
    }
}

static void gpio_init(void)
{
    GPIO_InitTypeDef gpio = {0};

    LED_GPIO_CLK_EN;
    gpio.Pin   = LED_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(LED_GPIO_PORT, &gpio);
    LED_OFF();
}

/* 收到一帧：回 ACK + 翻灯。本回调运行在中断上下文，禁止 HAL_Delay */
void app_on_frame(const uint8_t *payload, uint16_t len)
{
    static const uint8_t ack[] = {'A', 'C', 'K'};
    (void)payload;
    (void)len;

    LED_TOGGLE();
    usart_send_frame(ack, sizeof(ack));
}

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    MX_DMA_Init();          /* 必须在串口初始化之前，MspInit 里会用到 DMA 时钟 */
    MX_USART1_UART_Init();
    gpio_init();

    usart_start_rx();
    send_text("boot ok");

    uint32_t last_report = 0;
    uint32_t seq = 0;

    while (1) {
        const uint32_t now = HAL_GetTick();

        usart_poll_parse();     /* 解析放在主循环，缩短中断停留时间 */

        if (now - last_report >= 500U) {
            last_report = now;

            /* 心跳负载：魔数 + 序号 + 节拍，上位机可据此算丢包率 */
            uint8_t payload[8];
            payload[0] = 0x5A;
            payload[1] = (uint8_t)(seq >> 24);
            payload[2] = (uint8_t)(seq >> 16);
            payload[3] = (uint8_t)(seq >> 8);
            payload[4] = (uint8_t)seq;
            payload[5] = (uint8_t)(now >> 16);
            payload[6] = (uint8_t)(now >> 8);
            payload[7] = (uint8_t)now;

            usart_send_frame(payload, sizeof(payload));
            seq++;
        }
    }
}

void Error_Handler(void)
{
    __disable_irq();
    while (1) {
        /* 停在死循环，调试器可在此断点查看寄存器现场 */
    }
}

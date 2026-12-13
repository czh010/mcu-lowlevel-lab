/*
 * stm32f1xx_it.c - 中断服务程序
 *
 * 只做"把中断转交给 HAL"这一件事，业务处理放到主循环或回调函数里，
 * 避免中断嵌套时出现长临界区。
 */
#include "main.h"
#include "usart.h"

extern DMA_HandleTypeDef hdma_usart1_rx;
extern DMA_HandleTypeDef hdma_usart1_tx;

void SysTick_Handler(void)
{
    HAL_IncTick();
}

void DMA1_Channel4_IRQHandler(void)
{
    HAL_DMA_IRQHandler(&hdma_usart1_tx);
}

void DMA1_Channel5_IRQHandler(void)
{
    HAL_DMA_IRQHandler(&hdma_usart1_rx);
}

void USART1_IRQHandler(void)
{
    HAL_UART_IRQHandler(&huart1);
}

/* HardFault 现场保留在 volatile 全局变量里，便于用调试器回看 */
volatile uint32_t g_hardfault_pc;
volatile uint32_t g_hardfault_lr;

void HardFault_Handler(void)
{
    __asm volatile ("mov %0, lr" : "=r" (g_hardfault_lr));
    __asm volatile ("mrs %0, psp" : "=r" (g_hardfault_pc));
    while (1) {
    }
}

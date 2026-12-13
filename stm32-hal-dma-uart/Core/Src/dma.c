/*
 * dma.c - DMA1 通道使能
 *
 * STM32F103 上 USART1_RX 固定映射 DMA1_Channel5，USART1_TX 映射 DMA1_Channel4。
 * NVIC 优先级必须低于 USART1 中断，否则空闲中断可能被 DMA 中断长时间抢占。
 */
#include "dma.h"

void MX_DMA_Init(void)
{
    __HAL_RCC_DMA1_CLK_ENABLE();

    HAL_NVIC_SetPriority(DMA1_Channel4_IRQn, 1, 0);
    HAL_NVIC_EnableIRQ(DMA1_Channel4_IRQn);

    HAL_NVIC_SetPriority(DMA1_Channel5_IRQn, 1, 0);
    HAL_NVIC_EnableIRQ(DMA1_Channel5_IRQn);
}

#ifndef __BSP_USART_H
#define __BSP_USART_H

#include "stm32f10x.h"

/*
 * USART1 串口：野火指南者 USB 转串口(CH340)接在 PA9(TX)/PA10(RX)。
 * mcuisp 烧录和本串口调试助手用的都是这一路，参数固定 115200-8-N-1。
 */
void USART1_Init(uint32_t baud);          /* 初始化 USART1，如 USART1_Init(115200) */
void USART1_SendByte(uint8_t b);          /* 发送一个字节 */
void USART1_SendString(const char *s);    /* 发送字符串 */
void USART1_RX_FrameHandler(void);        /* 接收帧处理：一次发送只取首字符（在 IRQ 中调用） */

/* 串口命令接收状态：USART1_IRQHandler 写，SysTick 任务读
 *   一次点击发送可能带多个字节，只取第一个字符作为命令 */
extern volatile uint8_t g_uartCmd;         /* 本次发送的第一个字符（命令 '1'~'8'） */
extern volatile uint8_t g_uartCmdPending;  /* 1 = 已收到一个待处理的命令 */

#endif /* __BSP_USART_H */

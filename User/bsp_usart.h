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

#endif /* __BSP_USART_H */

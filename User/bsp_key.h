#ifndef __BSP_KEY_H
#define __BSP_KEY_H

#include "stm32f10x.h"

/* ============================================================================
 * 硬件配置 —— 野火指南者原理图
 *   KEY1 -> PA0，KEY2 -> PC13
 *   电路：按键一端接 3V3，另一端经 1K 接 MCU IO，4.7K 下拉到 GND，104 电容消抖。
 *   结论：未按下 = 低电平，按下 = 高电平。GPIO 配置为浮空输入。
 *
 * 【本次改动】K1/K2 不再用 EXTI 外部中断，改为在 SysTick 中断里
 *   每 10ms 定时扫描 + 软件消抖，置事件标志；主循环/按键处理由 SysTick 任务统一调度。
 * ========================================================================== */
#define KEY_K1_PORT                GPIOA
#define KEY_K1_CLK                 RCC_APB2Periph_GPIOA
#define KEY_K1_PIN                 GPIO_Pin_0
#define KEY_K1_PRESSED_LEVEL       1

#define KEY_K2_PORT                GPIOC
#define KEY_K2_CLK                 RCC_APB2Periph_GPIOC
#define KEY_K2_PIN                 GPIO_Pin_13
#define KEY_K2_PRESSED_LEVEL       1

#define KEY_GPIO_MODE              GPIO_Mode_IN_FLOATING

/* 消抖：扫描周期 10ms，连续 KEY_DEBOUNCE_SCAN 次电平一致才确认（约 20ms） */
#define KEY_DEBOUNCE_SCAN          2u

/* 状态初值：上电默认 LED 显示开启、蜂鸣器关闭 */
#define KEY_LED_DEFAULT_ON         1u
#define KEY_BEEP_DEFAULT_OFF       0u

/* 按键翻转后的状态 */
typedef struct
{
    uint8_t led_on;      /* K1: 1 = LED 允许点亮/闪烁；0 = 全部熄灭 */
    uint8_t beep_on;     /* K2: 1 = 蜂鸣器响；0 = 蜂鸣器停 */
} KEY_State_t;

extern KEY_State_t g_keyState;
extern volatile uint8_t g_k1Event;   /* SysTick 扫描到有效按下置 1，任务处理后清 0 */
extern volatile uint8_t g_k2Event;

/* 对外接口 */
void     KEY_Init(void);             /* 初始化按键 GPIO（无 EXTI / 无 NVIC） */
void     KEY_Scan(void);             /* 由 SysTick 每 10ms 调用：扫描 + 消抖 + 置事件标志 */
void     KEY_K1_Toggle(void);        /* K1 翻转 LED 使能 */
void     KEY_K2_Toggle(void);        /* K2 翻转蜂鸣器 */
uint8_t  KEY_IsLedEnabled(void);
uint8_t  KEY_IsBeepOn(void);

#endif /* __BSP_KEY_H */

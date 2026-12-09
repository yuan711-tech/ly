#ifndef __BSP_KEY_H
#define __BSP_KEY_H

#include "stm32f10x.h"

/* ============================================================================
 * 硬件配置 —— 已按《野火指南者原理图 2020-05-06》逐项核对
 *
 * KEY1 -> PA0，KEY2 -> PC13
 * 电路：按键一端接 3V3，另一端经 R7/R11(1K) 接 MCU IO，并由 R4/R5(4.7K)
 *       下拉到 GND，C6/C14(104) 并在按键两端做硬件消抖。
 * 结论：未按下 = 低电平，按下 = 高电平（外部已有下拉电阻）。
 * GPIO 应配置为浮空输入 GPIO_Mode_IN_FLOATING。
 * ========================================================================== */
#define KEY_K1_PORT                GPIOA
#define KEY_K1_CLK                 RCC_APB2Periph_GPIOA
#define KEY_K1_PIN                 GPIO_Pin_0
#define KEY_K1_PRESSED_LEVEL       1        /* 按下为高电平（原理图确认） */

#define KEY_K2_PORT                GPIOC
#define KEY_K2_CLK                 RCC_APB2Periph_GPIOC
#define KEY_K2_PIN                 GPIO_Pin_13
#define KEY_K2_PRESSED_LEVEL       1        /* 按下为高电平（原理图确认） */

/* 外部已有 4.7K 下拉，用浮空输入即可；如需更强抗干扰可改为 GPIO_Mode_IPD */
#define KEY_GPIO_MODE              GPIO_Mode_IN_FLOATING

/* 纯软件消抖循环次数（不使用任何定时器）。
 * 约 72MHz 主频下 50000 次空循环为零点几毫秒量级；若抖动明显请调大。 */
#define KEY_DEBOUNCE_LOOP          50000UL

/* 状态初值：上电默认 LED 显示开启（流水灯照常闪烁）、蜂鸣器关闭 */
#define KEY_LED_DEFAULT_ON         1u
#define KEY_BEEP_DEFAULT_OFF       0u

/* ========================================================================== */

/* K1/K2 翻转后的状态，供主循环读取 */
typedef struct
{
    uint8_t led_on;      /* K1: 1 = LED 允许点亮/闪烁；0 = 全部熄灭 */
    uint8_t beep_on;     /* K2: 1 = 蜂鸣器响；0 = 蜂鸣器停 */
} KEY_State_t;

extern KEY_State_t g_keyState;

void     KEY_GPIO_Init(void);
void     KEY_Scan(void);                 /* 在 main 的 while(1) 中循环调用 */
void     KEY_K1_Toggle(void);            /* K1 翻转控制函数 */
void     KEY_K2_Toggle(void);            /* K2 翻转控制函数 */
uint8_t  KEY_IsLedEnabled(void);
uint8_t  KEY_IsBeepOn(void);

#endif /* __BSP_KEY_H */

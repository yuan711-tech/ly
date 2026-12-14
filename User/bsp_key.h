#ifndef __BSP_KEY_H
#define __BSP_KEY_H

#include "stm32f10x.h"

/* ============================================================================
 * 硬件配置 —— 野火指南者原理图
 * KEY1 -> PA0，KEY2 -> PC13
 * 电路：按键一端接 3V3，另一端经 1K 电阻接 MCU IO，并由 4.7K 下拉到 GND，
 *       C6/C14(104) 并在按键两端做硬件消抖。
 * 结论：未按下 = 低电平，按下 = 高电平。GPIO 配置为浮空输入。
 *
 * 【本次改动】K1/K2 由"主循环轮询"改为 EXTI 外部中断驱动：
 *   K1(PA0)  -> EXTI0  -> EXTI0_IRQHandler
 *   K2(PC13) -> EXTI13 -> EXTI15_10_IRQHandler
 *   上升沿触发（按下瞬间）。中断里只置事件标志，主循环立即响应，
 *   因此按键捕捉不依赖主循环扫描周期，响应更灵敏、不丢按键。
 * ========================================================================== */
#define KEY_K1_PORT                GPIOA
#define KEY_K1_CLK                 RCC_APB2Periph_GPIOA
#define KEY_K1_PIN                 GPIO_Pin_0
#define KEY_K1_PRESSED_LEVEL       1
#define KEY_K1_PORT_SOURCE         GPIO_PortSourceGPIOA
#define KEY_K1_PIN_SOURCE          GPIO_PinSource0
#define KEY_K1_EXTI_LINE           EXTI_Line0
#define KEY_K1_IRQn                EXTI0_IRQn

#define KEY_K2_PORT                GPIOC
#define KEY_K2_CLK                 RCC_APB2Periph_GPIOC
#define KEY_K2_PIN                 GPIO_Pin_13
#define KEY_K2_PRESSED_LEVEL       1
#define KEY_K2_PORT_SOURCE         GPIO_PortSourceGPIOC
#define KEY_K2_PIN_SOURCE          GPIO_PinSource13
#define KEY_K2_EXTI_LINE           EXTI_Line13
#define KEY_K2_IRQn                EXTI15_10_IRQn

#define KEY_GPIO_MODE              GPIO_Mode_IN_FLOATING

/* 软件消抖时间(ms)：与硬件 104 电容配合，过滤抖动造成的重复边沿 */
#define KEY_DEBOUNCE_MS            20u

/* 状态初值：上电默认 LED 显示开启（流水灯照常闪烁）、蜂鸣器关闭 */
#define KEY_LED_DEFAULT_ON         1u
#define KEY_BEEP_DEFAULT_OFF       0u

/* 由中断服务程序调用：把 GPIO 事件转换为按键事件（内部带消抖） */
void KEY_K1_EXTI_Handler(void);
void KEY_K2_EXTI_Handler(void);

/* K1/K2 翻转后的状态，供主循环读取 */
typedef struct
{
    uint8_t led_on;      /* K1: 1 = LED 允许点亮/闪烁；0 = 全部熄灭 */
    uint8_t beep_on;     /* K2: 1 = 蜂鸣器响；0 = 蜂鸣器停 */
} KEY_State_t;

extern KEY_State_t g_keyState;

/* 外部中断产生的按键事件标志（中断里置 1，主循环读取后清 0） */
extern volatile uint8_t g_k1Event;
extern volatile uint8_t g_k2Event;

/* 对外接口 */
void     KEY_EXTI_Init(void);          /* 初始化 GPIO + AFIO + EXTI + NVIC */
void     KEY_K1_Toggle(void);          /* K1 翻转控制函数 */
void     KEY_K2_Toggle(void);          /* K2 翻转控制函数 */
uint8_t  KEY_IsLedEnabled(void);
uint8_t  KEY_IsBeepOn(void);

#endif /* __BSP_KEY_H */

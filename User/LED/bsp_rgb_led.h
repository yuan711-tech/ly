#ifndef __BSP_RGB_LED_H
#define __BSP_RGB_LED_H

#include "stm32f10x.h"

/*
 * 野火“指南者”开发板板载 RGB 三色 LED（原理图第 2 页，D3 / RGBLED_5MM）：
 *   R(红) -> PB5  TIM3_CH2  限流电阻 470R / R26
 *   G(绿) -> PB0  TIM3_CH3  限流电阻 330R / R24
 *   B(蓝) -> PB1  TIM3_CH4  限流电阻 100R / R44
 *   三个 LED 的阳极接在一起并接到 3V3 —— 共阳接法，低电平点亮。
 *
 * 【共阴 / 共阳 电平逻辑说明】
 *   本原理图确认是共阳：公共端接 3V3，GPIO 输出低电平点亮、高电平熄灭。
 *   如果换用共阴接法（公共端接 GND），只需把下面两个宏的值对调：
 *       #define RGBLED_ON_LEVEL     1u
 *       #define RGBLED_OFF_LEVEL    0u
 *   其余初始化和控制函数都不用改。
 */

#define RGBLED_GPIO_PORT     GPIOB
#define RGBLED_GPIO_CLK      RCC_APB2Periph_GPIOB
#define RGBLED_R_PIN         GPIO_Pin_5
#define RGBLED_G_PIN         GPIO_Pin_0
#define RGBLED_B_PIN         GPIO_Pin_1
#define RGBLED_ALL_PINS      (RGBLED_R_PIN | RGBLED_G_PIN | RGBLED_B_PIN)

/* 点亮 / 熄灭时 GPIO 实际输出的电平：共阳=低电平亮；共阴=高电平亮 */
#define RGBLED_ON_LEVEL      0u
#define RGBLED_OFF_LEVEL     1u

void RGBLED_Init(void);
void RGBLED_RedOn(void);
void RGBLED_GreenOn(void);
void RGBLED_BlueOn(void);
void RGBLED_Off(void);

/**
  * @brief  任意组合设色（三路独立开关）
  * @param  rOn  红灯：1 点亮，0 熄灭
  * @param  gOn  绿灯：1 点亮，0 熄灭
  * @param  bOn  蓝灯：1 点亮，0 熄灭
  * @note   组合示例：红(1,0,0) 黄(1,1,0) 绿(0,1,0) 青(0,1,1)
  *                  蓝(0,0,1) 品红(1,0,1) 白(1,1,1) 灭(0,0,0)
  */
void RGBLED_SetColor(uint8_t rOn, uint8_t gOn, uint8_t bOn);

#endif /* __BSP_RGB_LED_H */

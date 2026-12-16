#ifndef __BSP_DHT11_H
#define __BSP_DHT11_H

#include "stm32f10x.h"

/* ============================================================================
 * DHT11 温湿度传感器（单总线）
 *   野火指南者原理图：DHT11/DS18B20 接口的数据线 = PE6
 *   接口引脚定义：1-VDD  2-DATA  3-NC/GND  4-GND
 *
 *   传感器三根线接法：VCC -> 3V3, GND -> GND, DATA -> PE6
 *   如果你的 DATA 实际接在别的引脚，只改下面 PORT/CLK/PIN 三行即可。
 * ========================================================================== */
#define DHT11_PORT          GPIOE
#define DHT11_CLK           RCC_APB2Periph_GPIOE
#define DHT11_PIN           GPIO_Pin_6

/* 读取到的温湿度（DHT11 整数部分有效；小数位通常为 0） */
typedef struct
{
    uint8_t humidity_int;      /* 湿度整数，% */
    uint8_t humidity_dec;      /* 湿度小数 */
    uint8_t temperature_int;   /* 温度整数，摄氏度 */
    uint8_t temperature_dec;   /* 温度小数 */
} DHT11_Data;

void    DHT11_Init(void);
uint8_t DHT11_Read(DHT11_Data *data);   /* 返回 0=成功, 1=失败/校验错 */

#endif /* __BSP_DHT11_H */

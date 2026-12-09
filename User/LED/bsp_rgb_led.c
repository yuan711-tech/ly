#include "bsp_rgb_led.h"

/**
  * @brief  写单个颜色通道的亮/灭电平
  * @param  pin   颜色对应的 GPIO 引脚
  * @param  level RGBLED_ON_LEVEL（点亮）或 RGBLED_OFF_LEVEL（熄灭）
  * @note   共阳接法下：输出低电平 -> LED 导通点亮；输出高电平 -> 截止熄灭。
  *         若改为共阴接法，只要把头文件里两个 LEVEL 宏对调即可。
  */
static void RGBLED_Write(uint16_t pin, uint8_t level)
{
    if (level == RGBLED_ON_LEVEL)
    {
        GPIO_ResetBits(RGBLED_GPIO_PORT, pin);   /* 共阳：低电平点亮 */
    }
    else
    {
        GPIO_SetBits(RGBLED_GPIO_PORT, pin);     /* 共阳：高电平熄灭 */
    }
}

/**
  * @brief  初始化 RGB LED GPIO（PB0 / PB1 / PB5，推挽输出 50MHz，默认全灭）
  * @param  无
  * @retval 无
  */
void RGBLED_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(RGBLED_GPIO_CLK, ENABLE);

    GPIO_InitStructure.GPIO_Pin   = RGBLED_ALL_PINS;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(RGBLED_GPIO_PORT, &GPIO_InitStructure);

    RGBLED_Off();   /* 上电默认三种颜色都熄灭 */
}

/**
  * @brief  点亮红灯（PB5 输出点亮电平，其余两路熄灭）
  */
void RGBLED_RedOn(void)
{
    RGBLED_Off();
    RGBLED_Write(RGBLED_R_PIN, RGBLED_ON_LEVEL);
}

/**
  * @brief  点亮绿灯（PB0 输出点亮电平，其余两路熄灭）
  */
void RGBLED_GreenOn(void)
{
    RGBLED_Off();
    RGBLED_Write(RGBLED_G_PIN, RGBLED_ON_LEVEL);
}

/**
  * @brief  点亮蓝灯（PB1 输出点亮电平，其余两路熄灭）
  */
void RGBLED_BlueOn(void)
{
    RGBLED_Off();
    RGBLED_Write(RGBLED_B_PIN, RGBLED_ON_LEVEL);
}

/**
  * @brief  熄灭全部三色 LED（PB0 / PB1 / PB5 输出熄灭电平）
  */
void RGBLED_Off(void)
{
    RGBLED_Write(RGBLED_ALL_PINS, RGBLED_OFF_LEVEL);
}

/**
  * @brief  任意组合设色：红绿蓝三路独立开关
  * @param  rOn  1 点亮红灯、0 熄灭
  * @param  gOn  1 点亮绿灯、0 熄灭
  * @param  bOn  1 点亮蓝灯、0 熄灭
  * @note   先全部熄灭再点亮指定通道，避免切换瞬间出现多余颜色。
  */
void RGBLED_SetColor(uint8_t rOn, uint8_t gOn, uint8_t bOn)
{
    RGBLED_Off();

    if (rOn)
    {
        RGBLED_Write(RGBLED_R_PIN, RGBLED_ON_LEVEL);
    }
    if (gOn)
    {
        RGBLED_Write(RGBLED_G_PIN, RGBLED_ON_LEVEL);
    }
    if (bOn)
    {
        RGBLED_Write(RGBLED_B_PIN, RGBLED_ON_LEVEL);
    }
}

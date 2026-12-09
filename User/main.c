#include "stm32f10x.h"
#include "bsp_systick.h"
#include "bsp_rgb_led.h"
#include "bsp_beep.h"
#include "bsp_key.h"

/**
  * @brief  七彩流水灯 + 按键控制（野火指南者 / STM32F103 / 标准库）
  *
  * 原理图引脚（MCU_GPIO_A / 用户提供的截图，已逐项核对）：
  *   KEY1(PA0)  -> 控制 LED
  *   KEY2(PC13) -> 控制蜂鸣器
  *   BEEP(PA8)  -> 蜂鸣器，高电平响（NPN 三极管驱动）
  *   LED_R(PB5) / LED_G(PB0) / LED_B(PB1)，共阳、低电平点亮
  *
  * 流水灯部分（保持原有整体效果不变）：
  *   红 -> 黄 -> 绿 -> 青 -> 蓝 -> 品红 -> 白 -> 品红 -> ... -> 红，
  *   每种颜色亮 500ms，到两端折返。
  *
  * 按键部分（新增，与闪烁并行）：
  *   K1：按一下翻转 LED 显示 —— 灭 -> 恢复原 7 色闪烁，亮 -> 全部熄灭；
  *   K2：按一下翻转蜂鸣器 —— 响 / 停。
  *   均用变量记录状态（g_keyState.led_on / beep_on），按一次翻转一次。
  *   检测在主循环里循环读电平 + 纯软件循环消抖 + 只在按下沿翻转，
  *   不使用任何定时器中断。
  *
  * 【为什么把 500ms 拆成 50×10ms】
  *   原来的 Delay_ms(500) 是阻塞的，一轮 12 色 = 6 秒才扫一次按键，
  *   按键会"没反应"。拆分后每 10ms 扫一次键、刷新一次 LED，
  *   50 次合计仍是 500ms —— 流水灯节奏完全不变，按键响应快至 10ms 级。
  */

/* 每种颜色 = (R, G, B)，1 点亮 / 0 熄灭 */
typedef struct
{
    uint8_t r;
    uint8_t g;
    uint8_t b;
} RGB_Color;

static const RGB_Color COLOR_TABLE[7] =
{
    {1, 0, 0},   /* 0 红   */
    {1, 1, 0},   /* 1 黄   */
    {0, 1, 0},   /* 2 绿   */
    {0, 1, 1},   /* 3 青   */
    {0, 0, 1},   /* 4 蓝   */
    {1, 0, 1},   /* 5 品红 */
    {1, 1, 1}    /* 6 白   */
};

#define COLOR_COUNT     (sizeof(COLOR_TABLE) / sizeof(COLOR_TABLE[0]))
#define COLOR_HOLD_MS   500u    /* 每种颜色点亮时长：保持原来的 500ms */
#define SCAN_STEP_MS    10u     /* 按键扫描间隔：10ms */

/* 当前应显示的颜色，供 LED_Refresh 在扫键后即时刷新 */
static RGB_Color g_curColor = {0, 0, 0};

/**
  * @brief  按 K1 状态即时刷新 LED：led_on=0 全灭；=1 显示当前颜色
  */
static void LED_Refresh(void)
{
    if (KEY_IsLedEnabled())
    {
        RGBLED_SetColor(g_curColor.r, g_curColor.g, g_curColor.b);
    }
    else
    {
        RGBLED_Off();
    }
}

/**
  * @brief  延时期间穿插按键扫描与 LED 刷新，总时长 = ms
  * @note   每 10ms 扫一次 K1/K2 并刷新 LED，K1 翻转后立即生效。
  */
static void Delay_WithKeyScan(uint16_t ms)
{
    uint16_t n = ms / SCAN_STEP_MS;
    while (n--)
    {
        KEY_Scan();       /* K1/K2 按下沿翻转 */
        LED_Refresh();    /* K1 翻转后 10ms 内立即生效，不必等下一个颜色周期 */
        Delay_ms(SCAN_STEP_MS);
    }
}

int main(void)
{
    uint8_t i;

    SysTick_Init();    /* 1ms 滴答：Delay_ms 依赖它 */
    RGBLED_Init();     /* PB0/PB1/PB5 推挽输出，默认全灭 */
    BEEP_Init();       /* PA8 推挽输出，默认关闭 */
    KEY_GPIO_Init();   /* PA0 / PC13 浮空输入（外部 4.7K 下拉，按下为高） */

    LED_Refresh();     /* 上电默认：led_on=1 -> 流水灯开始闪烁 */

    while (1)
    {
        /* 正向：红 -> 白 */
        for (i = 0; i < COLOR_COUNT; i++)
        {
            g_curColor = COLOR_TABLE[i];
            LED_Refresh();
            Delay_WithKeyScan(COLOR_HOLD_MS);
        }

        /* 反向：白 -> 红（折返时不重复两端点） */
        for (i = COLOR_COUNT - 2; i > 0; i--)
        {
            g_curColor = COLOR_TABLE[i];
            LED_Refresh();
            Delay_WithKeyScan(COLOR_HOLD_MS);
        }
    }
}

/*********************************************END OF FILE**********************/

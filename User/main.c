#include "stm32f10x.h"
#include "bsp_systick.h"
#include "bsp_rgb_led.h"
#include "bsp_beep.h"
#include "bsp_key.h"
#include "bsp_usart.h"

/**
  * @brief  七彩流水灯 + 按键控制（野火指南者 / STM32F103 / 标准库）
  *
  * 原理图引脚：
  *   KEY1(PA0)  -> EXTI0      -> 控制 LED 亮/灭
  *   KEY2(PC13) -> EXTI15_10  -> 控制蜂鸣器响/停
  *   BEEP(PA8)  -> 蜂鸣器，高电平响
  *   LED_R(PB5) / LED_G(PB0) / LED_B(PB1)，共阳、低电平点亮
  *
  * 流水灯（保持原效果不变）：
  *   红 -> 黄 -> 绿 -> 青 -> 蓝 -> 品红 -> 白 -> 品红 -> ... -> 红，
  *   每种颜色亮 500ms，到两端折返。
  *
  * 【本次改动：按键改为外部中断】
  *   原来按键在主循环里轮询 + 纯软件循环消抖，必须等扫描到才响应。
  *   现在 K1/K2 接到 EXTI 外部中断：按下瞬间进入中断置事件标志，
  *   主循环随时检测标志并立即翻转 LED / 蜂鸣器，响应更灵敏、不丢按键。
  *   中断里只置标志、清中断位（带 20ms 消抖），耗时极短。
  *   流水灯仍用 500ms 节奏，拆成 50×10ms 循环检测事件标志。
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
#define SCAN_STEP_MS    10u     /* 事件标志检测间隔：10ms */

/* 当前应显示的颜色 */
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
  * @brief  处理外部中断产生的按键事件（K1/K2）
  * @note   中断只置标志，这里做实际的翻转动作并立即刷新 LED
  */
static void KEY_ProcessEvents(void)
{
    if (g_k1Event)
    {
        g_k1Event = 0;          /* 清标志 */
        KEY_K1_Toggle();        /* 翻转 LED 使能 */
        LED_Refresh();          /* 立即生效，不必等当前颜色周期结束 */
    }

    if (g_k2Event)
    {
        g_k2Event = 0;          /* 清标志 */
        KEY_K2_Toggle();        /* 翻转蜂鸣器（内部已调用 BEEP_On/Off） */
    }
}

/**
  * @brief  延时期间穿插按键事件处理与 LED 刷新，总时长 = ms
  */
static void Delay_WithKeyEvent(uint16_t ms)
{
    uint16_t n = ms / SCAN_STEP_MS;
    while (n--)
    {
        KEY_ProcessEvents();   /* 响应 EXTI 产生的按键事件 */
        LED_Refresh();
        Delay_ms(SCAN_STEP_MS);
    }
}

int main(void)
{
    uint8_t i;

    SysTick_Init();      /* 1ms 滴答：Delay_ms 与按键消抖计时依赖它 */
    RGBLED_Init();       /* PB0/PB1/PB5 推挽输出，默认全灭 */
    BEEP_Init();         /* PA8 推挽输出，默认关闭 */
    KEY_EXTI_Init();     /* PA0/PC13 外部中断初始化（替代原 KEY_GPIO_Init） */
    USART1_Init(115200); /* 串口初始化：115200-8-N-1，开启接收中断做回显 */

    /* 上电提示：与串口回显实验一致 */
    USART1_SendString("\r\n=== USART1 RXNE interrupt echo ===\r\n");
    USART1_SendString("Baud 115200 8-N-1. Type a char, MCU echoes it back.\r\n");
    USART1_SendString("KEY1 toggles LED, KEY2 toggles BEEP.\r\n");

    LED_Refresh();       /* 上电默认：led_on=1 -> 流水灯开始闪烁 */

    while (1)
    {
        /* 正向：红 -> 白 */
        for (i = 0; i < COLOR_COUNT; i++)
        {
            g_curColor = COLOR_TABLE[i];
            LED_Refresh();
            Delay_WithKeyEvent(COLOR_HOLD_MS);   /* 串口不再自动发字母，只由回显中断收发 */
        }

        /* 反向：白 -> 红（折返时不重复两端点） */
        for (i = COLOR_COUNT - 2; i > 0; i--)
        {
            g_curColor = COLOR_TABLE[i];
            LED_Refresh();
            Delay_WithKeyEvent(COLOR_HOLD_MS);
        }
    }
}

/*********************************************END OF FILE**********************/

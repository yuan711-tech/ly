#include "stm32f10x.h"
#include "bsp_systick.h"
#include "bsp_rgb_led.h"
#include "bsp_beep.h"
#include "bsp_key.h"
#include "bsp_usart.h"

/**
  * @brief  七彩流水灯 + 按键控制 + 串口回显（野火指南者 / STM32F103 / 标准库）
  *
  * 原理图引脚：
  *   KEY1(PA0) / KEY2(PC13) : 按下为高电平
  *   BEEP(PA8)              : 蜂鸣器，高电平响
  *   LED_R(PB5) / LED_G(PB0) / LED_B(PB1) : 共阳，低电平点亮
  *
  * 【本次改动：全部任务交给 SysTick】
  *   系统只有 SysTick(1ms) 和 USART1 接收中断两种中断：
  *     - SysTick_Handler 每 1ms 调用 SysTick_Task()：
  *         每 10ms 扫描 K1/K2（软件消抖）并处理事件；
  *         每 500ms 切换一次流水灯颜色。
  *     - USART1 接收中断负责串口回显（硬件要求，保留）。
  *   主循环 while(1) 空转，不再有阻塞延时，也不再有 EXTI 外部中断。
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

#define COLOR_COUNT      (sizeof(COLOR_TABLE) / sizeof(COLOR_TABLE[0]))
#define COLOR_HOLD_MS    500u    /* 每种颜色点亮时长 */
#define KEY_SCAN_MS      10u     /* 按键扫描周期 */

/* 流水灯运行状态 */
static uint8_t  g_colorIndex = 0;    /* 当前颜色索引 */
static int8_t   g_colorDir   = 1;    /* 折返方向：+1 正向 / -1 反向 */
static RGB_Color g_curColor  = {0, 0, 0};
static uint32_t g_lastColorTick = 0; /* 上次换色的滴答时刻 */
static uint32_t g_lastScanTick  = 0; /* 上次扫描按键的滴答时刻 */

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
  * @brief  处理按键事件（K1 翻转 LED、K2 翻转蜂鸣器）
  */
static void KEY_ProcessEvents(void)
{
    if (g_k1Event)
    {
        g_k1Event = 0;
        KEY_K1_Toggle();
        LED_Refresh();
    }

    if (g_k2Event)
    {
        g_k2Event = 0;
        KEY_K2_Toggle();
    }
}

/**
  * @brief  前进一步流水灯：红->...->白->...->红，端点折返不重复
  */
static void Color_NextStep(void)
{
    if (g_colorDir > 0)
    {
        if (g_colorIndex >= COLOR_COUNT - 1)
        {
            g_colorDir = -1;                 /* 到白，转向 */
        }
        else
        {
            g_colorIndex++;
        }
    }
    else
    {
        if (g_colorIndex == 0)
        {
            g_colorDir = 1;                  /* 回到红，转向 */
        }
        else
        {
            g_colorIndex--;
        }
    }

    g_curColor = COLOR_TABLE[g_colorIndex];
    LED_Refresh();
}

/**
  * @brief  SysTick 任务：在 1ms 中断节拍里统一调度所有周期性任务
  * @note   本函数由 stm32f10x_it.c 的 SysTick_Handler() 调用
  */
void SysTick_Task(void)
{
    uint32_t now = SysTick_GetTick();

    /* 每 10ms 扫描一次按键（内部带软件消抖），并处理事件 */
    if ((uint32_t)(now - g_lastScanTick) >= KEY_SCAN_MS)
    {
        g_lastScanTick = now;
        KEY_Scan();
        KEY_ProcessEvents();
    }

    /* 每 500ms 切换一次流水灯颜色 */
    if ((uint32_t)(now - g_lastColorTick) >= COLOR_HOLD_MS)
    {
        g_lastColorTick = now;
        Color_NextStep();
    }
}

int main(void)
{
    SysTick_Init();      /* 系统节拍：1ms 一次中断，驱动全部任务 */
    RGBLED_Init();       /* PB0/PB1/PB5 推挽输出，默认全灭 */
    BEEP_Init();         /* PA8 推挽输出，默认关闭 */
    KEY_Init();          /* PA0/PC13 浮空输入（无 EXTI） */
    USART1_Init(115200); /* 串口 115200-8-N-1，接收中断做回显 */

    /* 上电提示 */
    USART1_SendString("\r\n=== SysTick driven: LED + KEY + USART echo ===\r\n");
    USART1_SendString("KEY1 toggles LED, KEY2 toggles BEEP.\r\n");
    USART1_SendString("Type a char, MCU echoes it back.\r\n");

    g_curColor = COLOR_TABLE[0]; /* 上电先显示红色 */
    LED_Refresh();

    /* 主循环空转：所有工作都由中断里的 SysTick_Task 完成 */
    while (1)
    {
    }
}

/*********************************************END OF FILE**********************/

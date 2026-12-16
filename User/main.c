#include "stm32f10x.h"
#include <stdio.h>
#include "bsp_systick.h"
#include "bsp_rgb_led.h"
#include "bsp_beep.h"
#include "bsp_key.h"
#include "bsp_usart.h"
#include "bsp_dht11.h"

/**
  * @brief  七彩流水灯 + 按键控制 + 串口单字符命令（野火指南者 / STM32F103 / 标准库）
  *
  * 原理图引脚：
  *   KEY1(PA0) / KEY2(PC13) : 按下为高电平
  *   BEEP(PA8)              : 蜂鸣器，高电平响
  *   LED_R(PB5) / LED_G(PB0) / LED_B(PB1) : 共阳，低电平点亮
  *
  * 【中断架构】系统只有 SysTick(1ms) 和 USART1 接收中断：
  *   - SysTick_Handler 每 1ms 调 SysTick_Task()：每 10ms 扫键消抖、检查串口命令、
  *     自动换色模式下每 500ms 切一次色。
  *   - USART1 接收中断：一次发送只取首字符（帧间隔判断），同帧后续字节丢弃。
  *   主循环 while(1) 空转，无阻塞延时。
  *
  * 【串口命令】调试助手手动发送一个字符（一次发送只认第一个）：
  *   '1' 红灯亮   '2' 绿灯亮   '3' 青灯亮   '4' 黄灯亮
  *   '5' 灯全灭   '6' 蜂鸣器响  '7' 蜂鸣器停  '8' 灯和蜂鸣器全停
  *   收到颜色/控制命令后自动换色停止，颜色保持，直到按键或新命令改变。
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
#define COLOR_HOLD_MS    500u    /* 自动换色模式下每种颜色点亮时长 */
#define KEY_SCAN_MS      10u     /* 按键扫描周期 */
#define DHT11_REPORT_MS  2000u   /* 温湿度上报周期：每 2 秒发一次到串口 */

/* 运行状态 */
static uint8_t  g_colorIndex   = 0;     /* 当前颜色索引 */
static int8_t   g_colorDir     = 1;     /* 折返方向：+1 正向 / -1 反向 */
static RGB_Color g_curColor    = {0, 0, 0};
static uint8_t  g_autoColor    = 1;     /* 1=自动流水灯；收到串口命令后置 0 进入手动保持 */
static uint32_t g_lastColorTick = 0;
static uint32_t g_lastScanTick  = 0;
static uint32_t g_lastDhtTick   = 0;    /* 上次读取温湿度的滴答时刻 */

/**
  * @brief  按状态即时刷新 LED：led_on=0 全灭；=1 显示当前颜色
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
  * @brief  自动换色前进一步：红->...->白->...->红，端点折返不重复
  */
static void Color_NextStep(void)
{
    if (g_colorDir > 0)
    {
        if (g_colorIndex >= COLOR_COUNT - 1)
        {
            g_colorDir = -1;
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
            g_colorDir = 1;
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
  * @brief  执行串口命令：取走命令、驱动 LED/蜂鸣器，并停止自动换色
  */
static void UART_ProcessCommand(void)
{
    if (!g_uartCmdPending)
    {
        return;
    }

    g_uartCmdPending = 0;   /* 取走命令，允许接收下一次发送 */

    switch (g_uartCmd)
    {
        case '1':           /* 红灯亮 */
            g_autoColor = 0;
            g_curColor  = COLOR_TABLE[0];
            g_keyState.led_on = 1;
            break;

        case '2':           /* 绿灯亮 */
            g_autoColor = 0;
            g_curColor  = COLOR_TABLE[2];
            g_keyState.led_on = 1;
            break;

        case '3':           /* 青灯亮 */
            g_autoColor = 0;
            g_curColor  = COLOR_TABLE[3];
            g_keyState.led_on = 1;
            break;

        case '4':           /* 黄灯亮 */
            g_autoColor = 0;
            g_curColor  = COLOR_TABLE[1];
            g_keyState.led_on = 1;
            break;

        case '5':           /* 灯全灭 */
            g_autoColor = 0;
            g_keyState.led_on = 0;
            break;

        case '6':           /* 蜂鸣器响 */
            g_keyState.beep_on = 1;
            BEEP_On();
            return;         /* 不动 LED，直接返回 */

        case '7':           /* 蜂鸣器停 */
            g_keyState.beep_on = 0;
            BEEP_Off();
            return;

        case '8':           /* 灯和蜂鸣器全停 */
            g_autoColor = 0;
            g_keyState.led_on  = 0;
            g_keyState.beep_on = 0;
            BEEP_Off();
            break;

        default:            /* 其它字符忽略 */
            return;
    }

    LED_Refresh();          /* 涉及 LED 的命令立即刷新 */
}

/**
  * @brief  读取 DHT11 并通过串口上报温湿度
  *         格式与示例一致：Temp:29C Humi:16%
  */
static void DHT11_Report(void)
{
    DHT11_Data dht;
    char buf[48];

    if (DHT11_Read(&dht) == 0)
    {
        /* DHT11 小数位通常为 0，按示例只显示整数 */
        sprintf(buf, "Temp:%dC Humi:%d%%\r\n",
                (int)dht.temperature_int, (int)dht.humidity_int);
    }
    else
    {
        sprintf(buf, "Temp:-- Humi:-- (DHT11 read error)\r\n");
    }

    USART1_SendString(buf);
}

/**
  * @brief  SysTick 任务：在 1ms 中断节拍里统一调度所有任务
  * @note   由 stm32f10x_it.c 的 SysTick_Handler() 调用
  */
void SysTick_Task(void)
{
    uint32_t now = SysTick_GetTick();

    /* 每 1ms 检查一次串口命令，响应及时 */
    UART_ProcessCommand();

    /* 每 10ms 扫描一次按键（内部带软件消抖），并处理事件 */
    if ((uint32_t)(now - g_lastScanTick) >= KEY_SCAN_MS)
    {
        g_lastScanTick = now;
        KEY_Scan();
        KEY_ProcessEvents();
    }

    /* 自动换色模式下，每 500ms 切换一次流水灯颜色 */
    if (g_autoColor && (uint32_t)(now - g_lastColorTick) >= COLOR_HOLD_MS)
    {
        g_lastColorTick = now;
        Color_NextStep();
    }

    /* 每 2 秒读取一次温湿度并上报串口（DHT11 采样周期需 >=1s） */
    if ((uint32_t)(now - g_lastDhtTick) >= DHT11_REPORT_MS)
    {
        g_lastDhtTick = now;
        DHT11_Report();
    }
}

int main(void)
{
    SysTick_Init();      /* 系统节拍：1ms 一次中断，驱动全部任务 */
    RGBLED_Init();       /* PB0/PB1/PB5 推挽输出，默认全灭 */
    BEEP_Init();         /* PA8 推挽输出，默认关闭 */
    KEY_Init();          /* PA0/PC13 浮空输入（无 EXTI） */
    DHT11_Init();        /* PE6 单总线温湿度传感器 */
    USART1_Init(115200); /* 串口 115200-8-N-1，接收中断 */

    /* 上电提示 */
    USART1_SendString("\r\n=== DHT11 Temp/Humi monitor (PE6) ===\r\n");
    USART1_SendString("Temp:Humi report every 2s. CMD: 1=RED 2=GREEN 3=CYAN 4=YELLOW 5=LED OFF 6=BEEP ON 7=BEEP OFF 8=ALL OFF\r\n");

    g_curColor = COLOR_TABLE[0]; /* 上电先显示红色 */
    LED_Refresh();

    /* 主循环空转：所有工作都由中断里的 SysTick_Task 完成 */
    while (1)
    {
    }
}

/*********************************************END OF FILE**********************/

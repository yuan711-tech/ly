#include "bsp_key.h"
#include "bsp_beep.h"        /* 使用工程已有的 BEEP_On() / BEEP_Off() */
#include "bsp_systick.h"     /* SysTick_GetTick()，用于消抖计时 */

/* 初始状态：LED 显示使能（保持流水灯上电即闪烁的原有效果）、蜂鸣器停止 */
KEY_State_t g_keyState = {KEY_LED_DEFAULT_ON, KEY_BEEP_DEFAULT_OFF};

/* 外部中断事件标志：中断里置 1，主循环读取并处理 */
volatile uint8_t g_k1Event = 0;
volatile uint8_t g_k2Event = 0;

/* 消抖用：记录上一次确认的边沿时间(ms) */
static volatile uint32_t s_k1LastTick = 0;
static volatile uint32_t s_k2LastTick = 0;

/* ---------------------------------------------------------------------------
 * 按键 GPIO + EXTI + NVIC 初始化
 *   K1(PA0) -> EXTI0 上升沿；K2(PC13) -> EXTI13 上升沿
 *   中断优先级：抢占 1、子优先级 1（SysTick 为系统异常，优先级更高，不受影响）
 * ------------------------------------------------------------------------- */
void KEY_EXTI_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    EXTI_InitTypeDef EXTI_InitStructure;
    NVIC_InitTypeDef NVIC_InitStructure;

    /* 1) 打开 GPIO 时钟，注意 AFIO 时钟必须开，否则 EXTI 线映射无效 */
    RCC_APB2PeriphClockCmd(KEY_K1_CLK | KEY_K2_CLK | RCC_APB2Periph_AFIO, ENABLE);

    /* 2) GPIO 配置为浮空输入（外部已有 4.7K 下拉） */
    GPIO_InitStructure.GPIO_Mode  = KEY_GPIO_MODE;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;

    GPIO_InitStructure.GPIO_Pin = KEY_K1_PIN;
    GPIO_Init(KEY_K1_PORT, &GPIO_InitStructure);

    GPIO_InitStructure.GPIO_Pin = KEY_K2_PIN;
    GPIO_Init(KEY_K2_PORT, &GPIO_InitStructure);

    /* 3) 把 PA0 / PC13 映射到对应的 EXTI 线 */
    GPIO_EXTILineConfig(KEY_K1_PORT_SOURCE, KEY_K1_PIN_SOURCE);
    GPIO_EXTILineConfig(KEY_K2_PORT_SOURCE, KEY_K2_PIN_SOURCE);

    /* 4) EXTI 线配置：中断模式、上升沿触发（按下为高电平） */
    EXTI_InitStructure.EXTI_Mode    = EXTI_Mode_Interrupt;
    EXTI_InitStructure.EXTI_Trigger = EXTI_Trigger_Rising;
    EXTI_InitStructure.EXTI_LineCmd = ENABLE;

    EXTI_InitStructure.EXTI_Line = KEY_K1_EXTI_LINE;
    EXTI_Init(&EXTI_InitStructure);

    EXTI_InitStructure.EXTI_Line = KEY_K2_EXTI_LINE;
    EXTI_Init(&EXTI_InitStructure);

    /* 5) NVIC 使能对应中断通道 */
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority        = 1;
    NVIC_InitStructure.NVIC_IRQChannelCmd                = ENABLE;

    NVIC_InitStructure.NVIC_IRQChannel = KEY_K1_IRQn;
    NVIC_Init(&NVIC_InitStructure);

    NVIC_InitStructure.NVIC_IRQChannel = KEY_K2_IRQn;
    NVIC_Init(&NVIC_InitStructure);
}

/* ---------------------------------------------------------------------------
 * 通用中断处理：确认按键确实按下 + 时间消抖，避免抖动重复触发
 * @param line      EXTI 线
 * @param port/pin  对应 GPIO
 * @param lastTick  上次确认时间戳(需保存到静态变量)
 * @retval 1=有效按下沿；0=抖动或重复
 * ------------------------------------------------------------------------- */
static uint8_t KEY_EXTI_Confirm(uint32_t line, GPIO_TypeDef *port, uint16_t pin,
                                volatile uint32_t *lastTick)
{
    uint32_t now = SysTick_GetTick();

    /* 先清中断标志，避免重复进入 */
    if (EXTI_GetITStatus(line) != RESET)
    {
        EXTI_ClearITPendingBit(line);
    }

    /* 时间消抖：两次有效边沿至少间隔 KEY_DEBOUNCE_MS */
    if ((uint32_t)(now - *lastTick) < KEY_DEBOUNCE_MS)
    {
        return 0;
    }

    /* 上升沿已发生，再确认电平确实为"按下" */
    if (GPIO_ReadInputDataBit(port, pin) != 1)
    {
        return 0;
    }

    *lastTick = now;
    return 1;
}

/* K1 的 EXTI0 中断处理（在 stm32f10x_it.c 的 EXTI0_IRQHandler 中调用） */
void KEY_K1_EXTI_Handler(void)
{
    if (KEY_EXTI_Confirm(KEY_K1_EXTI_LINE, KEY_K1_PORT, KEY_K1_PIN, &s_k1LastTick))
    {
        g_k1Event = 1;   /* 只置标志，翻转动作交给主循环，中断保持简短 */
    }
}

/* K2 的 EXTI15_10 中断处理（在 EXTI15_10_IRQHandler 中调用，仅处理 LINE13） */
void KEY_K2_EXTI_Handler(void)
{
    if (KEY_EXTI_Confirm(KEY_K2_EXTI_LINE, KEY_K2_PORT, KEY_K2_PIN, &s_k2LastTick))
    {
        g_k2Event = 1;
    }
}

/* K1 翻转控制：翻转 LED 使能状态 */
void KEY_K1_Toggle(void)
{
    g_keyState.led_on ^= 1u;
}

/* K2 翻转控制：翻转蜂鸣器状态，并调用已有 BEEP_On / BEEP_Off */
void KEY_K2_Toggle(void)
{
    g_keyState.beep_on ^= 1u;

    if (g_keyState.beep_on)
    {
        BEEP_On();
    }
    else
    {
        BEEP_Off();
    }
}

uint8_t KEY_IsLedEnabled(void)
{
    return g_keyState.led_on;
}

uint8_t KEY_IsBeepOn(void)
{
    return g_keyState.beep_on;
}

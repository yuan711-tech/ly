#include "bsp_key.h"
#include "bsp_beep.h"        /* 使用工程已有的 BEEP_On() / BEEP_Off() */

/* 初始状态：LED 显示使能（保持流水灯上电即闪烁的原有效果）、蜂鸣器停止 */
KEY_State_t g_keyState = {1, 0};

typedef struct
{
    GPIO_TypeDef *port;
    uint16_t      pin;
    uint8_t       pressedLevel;   /* 按下时的电平：0 或 1 */
    uint8_t       lastState;      /* 上一次“稳定”状态：0=未按下，1=按下 */
} KEY_Handle_t;

static KEY_Handle_t s_k1 = { KEY_K1_PORT, KEY_K1_PIN, KEY_K1_PRESSED_LEVEL, 0 };
static KEY_Handle_t s_k2 = { KEY_K2_PORT, KEY_K2_PIN, KEY_K2_PRESSED_LEVEL, 0 };

/* ---------------------------------------------------------------------------
 * 简单软件延时消抖：纯循环，不使用 SysTick、不使用任何定时器
 * ------------------------------------------------------------------------- */
static void KEY_Delay_Debounce(void)
{
    volatile uint32_t i = KEY_DEBOUNCE_LOOP;
    while (i--)
    {
        __NOP();
    }
}

/* 读取按键当前是否处于“按下”状态 */
static uint8_t KEY_Read(const KEY_Handle_t *key)
{
    return (GPIO_ReadInputDataBit(key->port, key->pin) == key->pressedLevel) ? 1u : 0u;
}

/* ---------------------------------------------------------------------------
 * 检测“按下沿”：从未按下 -> 按下，返回 1；否则返回 0。
 * 先检测到电平变化，延时消抖后再确认，确认变化才更新稳定状态。
 * 按住不放时 cur 与 lastState 相同，不会产生边沿，因此不会连跳。
 * ------------------------------------------------------------------------- */
static uint8_t KEY_PressEdge(KEY_Handle_t *key)
{
    uint8_t cur  = KEY_Read(key);
    uint8_t edge = 0;

    if (cur != key->lastState)
    {
        KEY_Delay_Debounce();
        cur = KEY_Read(key);

        if (cur != key->lastState)
        {
            if (cur == 1u)          /* 只在“按下沿”输出，松开沿不触发 */
            {
                edge = 1u;
            }
            key->lastState = cur;   /* 更新稳定状态 */
        }
    }

    return edge;
}

/* ---------------------------------------------------------------------------
 * 按键 GPIO 初始化
 * ------------------------------------------------------------------------- */
void KEY_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    /* 注意：K1 在 GPIOA，K2 在 GPIOC，两个端口时钟都要开 */
    RCC_APB2PeriphClockCmd(KEY_K1_CLK | KEY_K2_CLK, ENABLE);

    GPIO_InitStructure.GPIO_Mode  = KEY_GPIO_MODE;   /* 外部已有 4.7K 下拉 -> 浮空输入 */
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;

    /* K1 = PA0 */
    GPIO_InitStructure.GPIO_Pin = KEY_K1_PIN;
    GPIO_Init(KEY_K1_PORT, &GPIO_InitStructure);

    /* K2 = PC13 */
    GPIO_InitStructure.GPIO_Pin = KEY_K2_PIN;
    GPIO_Init(KEY_K2_PORT, &GPIO_InitStructure);
}

/* ---------------------------------------------------------------------------
 * K1 翻转控制：翻转 LED 使能状态（原有 7 色闪烁逻辑读取该标志）
 * ------------------------------------------------------------------------- */
void KEY_K1_Toggle(void)
{
    g_keyState.led_on ^= 1u;
}

/* ---------------------------------------------------------------------------
 * K2 翻转控制：翻转蜂鸣器状态，并直接调用已有 BEEP_On / BEEP_Off
 * ------------------------------------------------------------------------- */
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

/* ---------------------------------------------------------------------------
 * 主循环调用：循环读取 K1、K2，检测到按下沿才翻转一次
 * ------------------------------------------------------------------------- */
void KEY_Scan(void)
{
    if (KEY_PressEdge(&s_k1))
    {
        KEY_K1_Toggle();
    }

    if (KEY_PressEdge(&s_k2))
    {
        KEY_K2_Toggle();
    }
}

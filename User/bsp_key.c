#include "bsp_key.h"
#include "bsp_beep.h"        /* 使用工程已有的 BEEP_On() / BEEP_Off() */

/* 初始状态：LED 显示使能、蜂鸣器停止 */
KEY_State_t g_keyState = {KEY_LED_DEFAULT_ON, KEY_BEEP_DEFAULT_OFF};

/* 按键事件标志：SysTick 扫描里置 1，处理任务读取后清 0 */
volatile uint8_t g_k1Event = 0;
volatile uint8_t g_k2Event = 0;

/* 消抖用静态变量：上一次原始电平、稳定计数、稳定后的电平 */
static uint8_t s_k1Raw = 0, s_k1Cnt = 0, s_k1Stable = 0;
static uint8_t s_k2Raw = 0, s_k2Cnt = 0, s_k2Stable = 0;

/* ---------------------------------------------------------------------------
 * 按键 GPIO 初始化：PA0 / PC13 浮空输入，不再配置 EXTI 和 NVIC
 * ------------------------------------------------------------------------- */
void KEY_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(KEY_K1_CLK | KEY_K2_CLK, ENABLE);

    GPIO_InitStructure.GPIO_Mode  = KEY_GPIO_MODE;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;

    GPIO_InitStructure.GPIO_Pin = KEY_K1_PIN;
    GPIO_Init(KEY_K1_PORT, &GPIO_InitStructure);

    GPIO_InitStructure.GPIO_Pin = KEY_K2_PIN;
    GPIO_Init(KEY_K2_PORT, &GPIO_InitStructure);
}

/* ---------------------------------------------------------------------------
 * 单个按键消抖扫描：电平连续 N 次一致才认为稳定，检测"稳定后的下降/上升"产生事件
 * @param port/pin        GPIO 端口与引脚
 * @param pressedLevel    按下时的电平
 * @param raw/cnt/stable  该按键的状态变量（静态保存）
 * @retval 1 = 本次扫描确认了一次有效按下；0 = 无
 * ------------------------------------------------------------------------- */
static uint8_t KEY_ScanOne(GPIO_TypeDef *port, uint16_t pin, uint8_t pressedLevel,
                           uint8_t *raw, uint8_t *cnt, uint8_t *stable)
{
    uint8_t level = (GPIO_ReadInputDataBit(port, pin) != Bit_RESET) ? 1 : 0;
    uint8_t event = 0;

    if (level == *raw)
    {
        if (*cnt < KEY_DEBOUNCE_SCAN)
        {
            (*cnt)++;
        }
    }
    else
    {
        *raw = level;
        *cnt = 0;
    }

    /* 连续 N 次一致 => 电平稳定 */
    if (*cnt >= KEY_DEBOUNCE_SCAN)
    {
        /* 稳定为"按下"，且上一次稳定状态是"松开" => 产生一次按下事件（边沿） */
        if ((level == pressedLevel) && (*stable != pressedLevel))
        {
            event = 1;
        }
        *stable = level;
    }

    return event;
}

/* ---------------------------------------------------------------------------
 * 由 SysTick 中断每 10ms 调用一次：扫描 K1/K2，有效按下则置事件标志
 * ------------------------------------------------------------------------- */
void KEY_Scan(void)
{
    if (KEY_ScanOne(KEY_K1_PORT, KEY_K1_PIN, KEY_K1_PRESSED_LEVEL,
                    &s_k1Raw, &s_k1Cnt, &s_k1Stable))
    {
        g_k1Event = 1;
    }

    if (KEY_ScanOne(KEY_K2_PORT, KEY_K2_PIN, KEY_K2_PRESSED_LEVEL,
                    &s_k2Raw, &s_k2Cnt, &s_k2Stable))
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

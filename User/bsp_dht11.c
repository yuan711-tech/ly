#include "bsp_dht11.h"

/* ============================================================================
 * DHT11 单总线驱动
 *
 * 时序要求（数据手册）：
 *   主机拉低 >=18ms 起始信号 -> 拉高 20~40us -> 切输入等应答
 *   DHT11 应答：低 80us + 高 80us
 *   每位数据：低 50us 起始 + 高 26~28us(0) / 高 70us(1)
 *   共 40bit：湿度整数+湿度小数+温度整数+温度小数+校验和
 *
 * 关键点：本系统 SysTick 每 1ms 中断，会打断 us 级时序。
 *   故读取全程 __disable_irq() 关中断，us 延时用 DWT->CYCCNT 硬件计数器
 *   （CM3 内核周期计数器，不受中断影响），读完后 __enable_irq() 恢复。
 * ========================================================================== */

/* 数据线方向切换：推挽输出 / 上拉输入 */
#define DHT11_DIR_OUT()  do { DHT11_PORT->CRL &= ~(0x0F << (DHT11_PIN_BIT * 4)); \
                              DHT11_PORT->CRL |=  (0x03 << (DHT11_PIN_BIT * 4)); } while (0)  /* 输出 50MHz 推挽 */
#define DHT11_DIR_IN()   do { DHT11_PORT->CRL &= ~(0x0F << (DHT11_PIN_BIT * 4)); \
                              DHT11_PORT->CRL |=  (0x08 << (DHT11_PIN_BIT * 4)); } while (0)  /* 输入 上拉 */
#define DHT11_OUT_LOW()  (DHT11_PORT->BRR = DHT11_PIN)
#define DHT11_OUT_HIGH() (DHT11_PORT->BSRR = DHT11_PIN)
#define DHT11_READ_BIT() ((DHT11_PORT->IDR & DHT11_PIN) ? 1 : 0)

/* PE6 在 CRL 中的位号（引脚 0~7 用 CRL，每引脚 4 位） */
#define DHT11_PIN_BIT    6

/* 超时保护：等待应答/电平时最多循环次数 */
#define DHT11_TIMEOUT    100000u

/* ---------- 基于内核 DWT 周期计数器的精确 us 延时 ----------
 * 说明：本工程所用CMSIS版本未定义 DWT 结构体，故直接按内核地址访问。
 *   DEMCR  = 0xE000EDFC (bit24 TRCENA 使能跟踪)
 *   DWT_CR = 0xE0001000 (bit0  CYCCNTENA 使能计数器)
 *   DWT_CYCCNT = 0xE0001004 (32位周期计数)
 * 该计数器是硬件级，不受关中断影响，正好满足 DHT11 的 us 级时序。 */
#define DEMCR_ADDR      (*(volatile uint32_t *)0xE000EDFCu)
#define DWT_CR_ADDR     (*(volatile uint32_t *)0xE0001000u)
#define DWT_CYCCNT_ADDR (*(volatile uint32_t *)0xE0001004u)
#define DEMCR_TRCENA    (1u << 24)
#define DWT_CYCCNTENA   (1u << 0)

static void DWT_DelayInit(void)
{
    DEMCR_ADDR |= DEMCR_TRCENA;       /* 使能跟踪/调试组件 */
    DWT_CYCCNT_ADDR = 0;
    DWT_CR_ADDR |= DWT_CYCCNTENA;     /* 使能周期计数器 */
}

static void delay_us(uint32_t us)
{
    uint32_t ticks = us * (SystemCoreClock / 1000000u);
    uint32_t start = DWT_CYCCNT_ADDR;
    while ((DWT_CYCCNT_ADDR - start) < ticks)
    {
    }
}

/**
  * @brief  初始化 DHT11：使能 GPIOE 时钟，数据线置高空闲
  */
void DHT11_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(DHT11_CLK, ENABLE);

    DWT_DelayInit();   /* 启动 us 延时用的硬件计数器 */

    GPIO_InitStructure.GPIO_Pin   = DHT11_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(DHT11_PORT, &GPIO_InitStructure);

    DHT11_OUT_HIGH();  /* 空闲时数据线为高 */
}

/**
  * @brief  读一次 DHT11（40bit），带校验
  * @param  data 输出温湿度
  * @retval 0=成功 1=失败
  */
uint8_t DHT11_Read(DHT11_Data *data)
{
    uint8_t buf[5] = {0, 0, 0, 0, 0};
    uint8_t i, j;
    uint32_t timeout;

    __disable_irq();             /* 关中断，保护 us 级时序 */

    /* --- 主机发起始信号：拉低 18ms，拉高 20~40us --- */
    DHT11_DIR_OUT();
    DHT11_OUT_LOW();
    delay_us(18000);
    DHT11_OUT_HIGH();
    delay_us(30);

    /* --- 切输入，等 DHT11 应答 --- */
    DHT11_DIR_IN();
    timeout = DHT11_TIMEOUT;
    while (DHT11_READ_BIT() == 1)   /* 等 DHT11 拉低 */
    {
        if (--timeout == 0) { __enable_irq(); return 1; }
    }
    timeout = DHT11_TIMEOUT;
    while (DHT11_READ_BIT() == 0)   /* 等 DHT11 拉高（应答低 80us 结束） */
    {
        if (--timeout == 0) { __enable_irq(); return 1; }
    }
    timeout = DHT11_TIMEOUT;
    while (DHT11_READ_BIT() == 1)   /* 等 DHT11 拉低（应答高 80us 结束，准备传数据） */
    {
        if (--timeout == 0) { __enable_irq(); return 1; }
    }

    /* --- 读 40bit 数据 --- */
    for (i = 0; i < 5; i++)
    {
        for (j = 0; j < 8; j++)
        {
            timeout = DHT11_TIMEOUT;
            while (DHT11_READ_BIT() == 0)   /* 等每位起始低电平(50us)结束 */
            {
                if (--timeout == 0) { __enable_irq(); return 1; }
            }
            delay_us(40);                    /* 延时 40us 后采样：仍高=1，已低=0 */
            buf[i] <<= 1;
            if (DHT11_READ_BIT() == 1)
            {
                buf[i] |= 1;
            }
            timeout = DHT11_TIMEOUT;
            while (DHT11_READ_BIT() == 1)    /* 等本位高电平结束 */
            {
                if (--timeout == 0) { break; }
            }
        }
    }

    __enable_irq();              /* 恢复中断 */

    /* --- 校验和：前 4 字节之和 = 第 5 字节 --- */
    if ((uint8_t)(buf[0] + buf[1] + buf[2] + buf[3]) != buf[4])
    {
        return 1;
    }

    data->humidity_int    = buf[0];
    data->humidity_dec    = buf[1];
    data->temperature_int = buf[2];
    data->temperature_dec = buf[3];
    return 0;
}

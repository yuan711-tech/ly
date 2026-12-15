#include "bsp_usart.h"
#include "bsp_systick.h"     /* SysTick_GetTick()：用帧间隔判断"一次发送" */

/* 串口命令缓存：一次发送只取第一个字符（在 IRQHandler 里写，任务里读后清） */
volatile uint8_t g_uartCmd = 0;
volatile uint8_t g_uartCmdPending = 0;

/* 帧间隔：距离上一字节超过该时间，认为是新的一次发送（毫秒） */
#define CMD_FRAME_GAP_MS   20u
static uint32_t s_lastRxTick = 0;

/*
 * USART1 = PA9(TX) / PA10(RX)，野火指南者板载 CH340 USB 转串口。
 * 115200-8-N-1，与 mcuisp 烧录口、野火调试助手设置一致。
 * 开启 RXNE 接收中断：调试助手发一个字符，MCU 立刻回显一个字符。
 */
void USART1_Init(uint32_t baud)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    USART_InitTypeDef USART_InitStructure;
    NVIC_InitTypeDef NVIC_InitStructure;

    /* 使能时钟：GPIOA、USART1、AFIO 都在 APB2 */
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_USART1 | RCC_APB2Periph_AFIO, ENABLE);

    /* PA9 = USART1_TX，复用推挽输出 */
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_9;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    /* PA10 = USART1_RX，浮空输入 */
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_10;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    /* 串口参数：波特率 / 8 数据位 / 1 停止位 / 无校验 / 无硬件流控 / 收发都要 */
    USART_InitStructure.USART_BaudRate = baud;
    USART_InitStructure.USART_WordLength = USART_WordLength_8b;
    USART_InitStructure.USART_StopBits = USART_StopBits_1;
    USART_InitStructure.USART_Parity = USART_Parity_No;
    USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_InitStructure.USART_Mode = USART_Mode_Tx | USART_Mode_Rx;
    USART_Init(USART1, &USART_InitStructure);

    /* NVIC：使能 USART1 中断 */
    NVIC_InitStructure.NVIC_IRQChannel = USART1_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStructure);

    /* 使能接收中断：收到一个字节进一次 USART1_IRQHandler */
    USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);

    USART_Cmd(USART1, ENABLE);
}

/* 发送一个字节：等待发送寄存器空再写 */
void USART1_SendByte(uint8_t b)
{
    while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET);
    USART_SendData(USART1, b);
}

/* 发送字符串（遇 \0 结束） */
void USART1_SendString(const char *s)
{
    while (*s)
    {
        USART1_SendByte((uint8_t)*s++);
    }
}

/*
 * 串口接收帧处理（在 USART1_IRQHandler 中调用）：
 *   调试助手"手动发送"一次可能带出多个字节（如输入 123 发三个字节），
 *   这些字节到达间隔极短（115200 下约 0.09ms/字节）。
 *   这里用 SysTick 时间戳判断：距离上一字节 >= 20ms 才认为是"新的一次发送"，
 *   只处理这一帧的第一个字符（回显 + 存为命令），同帧后续字节全部丢弃。
 *   效果：不管输入多少字节，点一次发送，屏幕上只上去一个字符。
 */
void USART1_RX_FrameHandler(void)
{
    uint8_t ch;
    uint32_t now;

    if (USART_GetITStatus(USART1, USART_IT_RXNE) == RESET)
    {
        return;
    }

    ch  = (uint8_t)USART_ReceiveData(USART1);   /* 读数据寄存器清 RXNE */
    now = SysTick_GetTick();

    /* 帧首字节：距离上一次接收超过 20ms —— 这才是用户这次点的发送 */
    if ((uint32_t)(now - s_lastRxTick) >= CMD_FRAME_GAP_MS)
    {
        s_lastRxTick = now;
        if (g_uartCmdPending == 0)   /* 仅当上一条命令已被取走，才接收新命令 */
        {
            g_uartCmd       = ch;      /* 只存第一个字符作为命令 */
            g_uartCmdPending = 1;
            USART1_SendByte(ch);       /* 只回显这一个字符 */
        }
    }
    else
    {
        s_lastRxTick = now;   /* 同帧后续字节：只更新时间，丢弃不回显 */
    }
}

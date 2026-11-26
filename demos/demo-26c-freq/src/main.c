/**
 * demo-26c-freq（Wokwi 裸机可运行版）
 *
 * Wokwi 的 Blue Pill 对 TIM 输入捕获/NVIC 中断投递支持不完整，因此本 demo
 * 用最稳的方式演示频率测量：
 *   SysTick 每 1 ms 翻转 PA6（500 Hz 方波），PA6 在 diagram 中接 PA0；
 *   主循环轮询 PA0 上升沿，读取 TIM2 的 1 MHz 自由计数，计算周期/频率。
 * 串口每秒输出频率、周期、平均频率、边沿数。
 *
 * 真实板可把 PA0 换成外部信号；FreeRTOS 参考版本在 freertos-reference/。
 */
#include "main.h"

#include <stdio.h>
#include <string.h>

static UART_HandleTypeDef huart1;
static TIM_HandleTypeDef htim2;

static volatile uint32_t g_freq = 0;
static volatile uint32_t g_period_us = 0;
static volatile uint32_t g_edges = 0;
static volatile uint32_t g_sum = 0;
static volatile uint32_t g_count = 0;
static volatile uint32_t g_edge_overflow = 0;

#define RX_RING_SIZE 32U
static volatile uint8_t g_rx_ring[RX_RING_SIZE];
static volatile uint32_t g_rx_head = 0;
static volatile uint32_t g_rx_tail = 0;

static uint32_t s_last_cnt = 0;
static uint8_t s_have_last = 0;
static uint8_t s_last_level = 0;

static void SystemClock_Config(void);
static void GPIO_Init(void);
static void USART1_Init(void);
static void TIM2_Base_Init(void);
static void edge_poll(void);
static void uart_poll(void);

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    GPIO_Init();
    USART1_Init();
    TIM2_Base_Init();

    printf("\r\n[demo-26c] freq counter: SysTick PA6 500 Hz -> PA0, GPIO polling\r\n");
    printf("[demo-26c] TIM2 free-running at 1 MHz, no NVIC interrupt\r\n");

    uint32_t last_print = HAL_GetTick();
    char line[24];
    uint32_t line_len = 0;

    for (;;)
    {
        edge_poll();
        uart_poll();

        uint8_t byte;
        while (g_rx_tail != g_rx_head)
        {
            byte = g_rx_ring[g_rx_tail];
            g_rx_tail = (g_rx_tail + 1U) % RX_RING_SIZE;
            HAL_UART_Transmit(&huart1, &byte, 1, 10);

            if (byte == '\r' || byte == '\n')
            {
                if (line_len > 0U)
                {
                    line[line_len] = '\0';
                    if (strcmp(line, "reset") == 0)
                    {
                        g_sum = 0;
                        g_count = 0;
                        g_edges = 0;
                        printf("[demo-26c] statistics reset\r\n");
                    }
                    else
                    {
                        printf("[demo-26c] commands: reset | help\r\n");
                    }
                    line_len = 0;
                }
            }
            else if (line_len < sizeof(line) - 1U)
            {
                line[line_len++] = (char)byte;
            }
        }

        uint32_t now = HAL_GetTick();
        if ((uint32_t)(now - last_print) >= 1000U)
        {
            last_print = now;
            uint32_t count = g_count;
            uint32_t avg = (count > 0U) ? (g_sum / count) : 0U;
            printf("[demo-26c] freq=%lu Hz period=%lu us avg=%lu Hz edges=%lu ovf=%lu\r\n",
                   (unsigned long)g_freq, (unsigned long)g_period_us,
                   (unsigned long)avg, (unsigned long)g_edges,
                   (unsigned long)g_edge_overflow);
        }
    }
}

/* 轮询 PA0 上升沿，TIM2->CNT 为 1 MHz 时间戳 */
static void edge_poll(void)
{
    uint8_t level = (GPIOA->IDR & GPIO_PIN_0) ? 1U : 0U;

    if (level && !s_last_level)
    {
        uint32_t now = TIM2->CNT;
        if (s_have_last)
        {
            uint32_t diff = (now - s_last_cnt) & 0xFFFFU;
            if (diff > 0U)
            {
                g_period_us = diff;
                g_freq = TIMER_TICK_HZ / diff;
                g_sum += g_freq;
                g_count++;
            }
        }
        s_last_cnt = now;
        s_have_last = 1;
        g_edges++;
    }

    s_last_level = level;
}

/* 串口 RX 轮询：Wokwi 的 NVIC 中断投递不可靠 */
static void uart_poll(void)
{
    while (USART1->SR & USART_SR_RXNE)
    {
        uint8_t byte = (uint8_t)USART1->DR;
        uint32_t next = (g_rx_head + 1U) % RX_RING_SIZE;
        if (next != g_rx_tail)
        {
            g_rx_ring[g_rx_head] = byte;
            g_rx_head = next;
        }
    }
}

static void TIM2_Base_Init(void)
{
    __HAL_RCC_TIM2_CLK_ENABLE();
    htim2.Instance               = TIM2;
    htim2.Init.Prescaler         = 7;       /* 1 MHz */
    htim2.Init.CounterMode       = TIM_COUNTERMODE_UP;
    htim2.Init.Period            = 0xFFFF;
    htim2.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    HAL_TIM_Base_Init(&htim2);
    HAL_TIM_Base_Start(&htim2);
}

static void GPIO_Init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    LED_GPIO_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};

    /* PA0：被测信号输入 */
    gpio.Pin  = FREQ_IN_PIN;
    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(FREQ_IN_PORT, &gpio);

    /* PA6：SysTick 翻转的 500 Hz 信号源，diagram 中接 PA0 */
    gpio.Pin   = GPIO_PIN_6;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOA, &gpio);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_6, GPIO_PIN_RESET);

    gpio.Pin  = LED_PIN;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    HAL_GPIO_Init(LED_GPIO_PORT, &gpio);
    HAL_GPIO_WritePin(LED_GPIO_PORT, LED_PIN, GPIO_PIN_SET);
}

static void USART1_Init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_USART1_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};
    gpio.Pin   = GPIO_PIN_9;
    gpio.Mode  = GPIO_MODE_AF_PP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOA, &gpio);

    gpio.Pin  = GPIO_PIN_10;
    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &gpio);

    huart1.Instance          = USART1;
    huart1.Init.BaudRate     = 115200;
    huart1.Init.WordLength   = UART_WORDLENGTH_8B;
    huart1.Init.StopBits     = UART_STOPBITS_1;
    huart1.Init.Parity       = UART_PARITY_NONE;
    huart1.Init.Mode         = UART_MODE_TX_RX;
    huart1.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
    huart1.Init.OverSampling = UART_OVERSAMPLING_16;
    if (HAL_UART_Init(&huart1) != HAL_OK)
    {
        Error_Handler();
    }
}

int _write(int file, char *ptr, int len)
{
    (void)file;
    HAL_UART_Transmit(&huart1, (uint8_t *)ptr, (uint16_t)len, HAL_MAX_DELAY);
    return len;
}

static void SystemClock_Config(void)
{
    RCC->CFGR &= ~RCC_CFGR_SW;
    RCC->CFGR |= RCC_CFGR_SW_HSI;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_HSI) {}

    RCC->CFGR &= ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2);
    SystemCoreClock = 8000000;
}

/* SysTick 每 1 ms 翻转 PA6：上升沿每 2 ms 一次 -> 500 Hz */
void SysTick_Handler(void)
{
    HAL_IncTick();
    HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_6);
}

void Error_Handler(void)
{
    __disable_irq();
    while (1) {}
}

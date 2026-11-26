/**
 * demo-26a-daq（Wokwi 裸机可运行版）
 *
 * 命令（USART1，115200，回车结束）：
 *   start / stop / dump / help
 *
 * 数据流：主循环轮询 TIM2 UIF 置采样标志 -> 读 ADC1_IN0 -> 1024 点环形缓冲。
 * 命令流：主循环轮询 USART1 RXNE -> 64 字节环形缓冲 -> 回显/解析。
 * 原 FreeRTOS 版本在 freertos-reference/；Wokwi Blue Pill 的 SVC/PSP
 * 模拟不完整，FreeRTOS 任务无法启动。
 */
#include "main.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static UART_HandleTypeDef huart1;
static ADC_HandleTypeDef hadc1;
static TIM_HandleTypeDef htim2;

static volatile uint8_t g_rx_byte;
static volatile uint8_t g_running = 0;
static volatile uint8_t g_sample_flag = 0;
static volatile uint32_t g_write_idx = 0;
static volatile uint32_t g_sample_count = 0;
static uint16_t g_ring[RING_SIZE];

#define RX_RING_SIZE 64U
static volatile uint8_t g_rx_ring[RX_RING_SIZE];
static volatile uint32_t g_rx_head = 0;
static volatile uint32_t g_rx_tail = 0;

static void SystemClock_Config(void);
static void GPIO_Init(void);
static void USART1_Init(void);
static void ADC1_Init(void);
static void TIM2_Init(void);
static uint16_t adc_read(void);
static void process_line(char *line);
static void print_help(void);
static void uart_poll(void);
static void timer_poll(void);

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    GPIO_Init();
    USART1_Init();
    ADC1_Init();
    TIM2_Init();

    printf("\r\n[demo-26a] bare-metal DAQ: start/stop/dump/help\r\n");
    HAL_TIM_Base_Start(&htim2);

    char line[40];
    uint32_t line_len = 0;
    uint32_t last_print = HAL_GetTick();
    uint32_t last_btn = last_print;
    uint8_t btn_raw_prev = 1;
    uint8_t btn_stable = 1;
    uint8_t btn_cnt = 0;
    uint8_t btn_mode = 0;

    for (;;)
    {
        uart_poll();
        timer_poll();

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
                    process_line(line);
                    line_len = 0;
                }
            }
            else if (line_len < sizeof(line) - 1U)
            {
                line[line_len++] = (char)byte;
            }
        }

        uint32_t now = HAL_GetTick();

        /* PA1 按键兜底：部分 Wokwi 扩展版本的串口输入通道不工作 */
        if ((uint32_t)(now - last_btn) >= 20U)
        {
            last_btn = now;
            uint8_t raw = (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_1) == GPIO_PIN_SET) ? 1U : 0U;
            if (raw != btn_raw_prev)
            {
                btn_raw_prev = raw;
                btn_cnt = 0;
            }
            else if (btn_cnt < 2U)
            {
                btn_cnt++;
            }
            if (btn_cnt >= 2U && raw != btn_stable)
            {
                btn_stable = raw;
                if (btn_stable == 0U)
                {
                    if (btn_mode == 0U)
                    {
                        process_line("start");
                    }
                    else if (btn_mode == 1U)
                    {
                        process_line("stop");
                    }
                    else
                    {
                        process_line("dump");
                    }
                    btn_mode = (uint8_t)((btn_mode + 1U) % 3U);
                }
            }
        }

        if (g_sample_flag)
        {
            g_sample_flag = 0;
            if (g_running)
            {
                uint16_t sample = adc_read();
                g_ring[g_write_idx % RING_SIZE] = sample;
                g_write_idx++;
                g_sample_count++;
            }
        }

        if ((uint32_t)(now - last_print) >= 1000U)
        {
            last_print = now;
            printf("[demo-26a] t=%lu s running=%u samples=%lu write_idx=%lu\r\n",
                   (unsigned long)HAL_GetTick(), (unsigned)g_running,
                   (unsigned long)g_sample_count, (unsigned long)g_write_idx);
        }
    }
}

static void process_line(char *line)
{
    if (strcmp(line, "start") == 0)
    {
        g_running = 1;
        printf("[demo-26a] sampling started @ %u Hz\r\n", (unsigned)SAMPLE_RATE_HZ);
    }
    else if (strcmp(line, "stop") == 0)
    {
        g_running = 0;
        printf("[demo-26a] sampling stopped, samples=%lu\r\n",
               (unsigned long)g_sample_count);
    }
    else if (strcmp(line, "dump") == 0)
    {
        uint16_t buf[64];
        uint32_t end = g_write_idx;
        uint32_t start = (end > 64U) ? (end - 64U) : 0U;
        uint32_t n = end - start;
        for (uint32_t i = 0; i < n; i++)
        {
            buf[i] = g_ring[(start + i) % RING_SIZE];
        }

        printf("[demo-26a] dump %lu samples (idx %lu..%lu)\r\n",
               (unsigned long)n, (unsigned long)start, (unsigned long)end);
        for (uint32_t i = 0; i < n; i++)
        {
            printf("%lu:%u ", (unsigned long)(start + i), (unsigned)buf[i]);
            if ((i % 8U) == 7U)
            {
                printf("\r\n");
            }
        }
        printf("\r\n");
    }
    else if (strcmp(line, "help") == 0)
    {
        print_help();
    }
    else if (line[0] != '\0')
    {
        printf("[demo-26a] unknown command: %s (try help)\r\n", line);
    }
}

static void print_help(void)
{
    printf("[demo-26a] commands: start | stop | dump | help\r\n");
}

static uint16_t adc_read(void)
{
    uint16_t value = 0;
    if (HAL_ADC_Start(&hadc1) == HAL_OK)
    {
        if (HAL_ADC_PollForConversion(&hadc1, 2) == HAL_OK)
        {
            value = (uint16_t)HAL_ADC_GetValue(&hadc1);
        }
        HAL_ADC_Stop(&hadc1);
    }
    return value;
}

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

static void timer_poll(void)
{
    if (TIM2->SR & TIM_SR_UIF)
    {
        TIM2->SR = (uint16_t)~TIM_SR_UIF;
        g_sample_flag = 1;
    }
}

static void ADC1_Init(void)
{
    __HAL_RCC_ADC1_CLK_ENABLE();

    hadc1.Instance                   = ADC1;
    hadc1.Init.ScanConvMode          = ADC_SCAN_DISABLE;
    hadc1.Init.ContinuousConvMode    = DISABLE;
    hadc1.Init.DiscontinuousConvMode = DISABLE;
    hadc1.Init.ExternalTrigConv      = ADC_SOFTWARE_START;
    hadc1.Init.DataAlign             = ADC_DATAALIGN_RIGHT;
    hadc1.Init.NbrOfConversion       = 1;
    HAL_ADC_Init(&hadc1);

    ADC_ChannelConfTypeDef ch = {0};
    ch.Channel      = ADC_CHANNEL;
    ch.Rank         = ADC_REGULAR_RANK_1;
    ch.SamplingTime = ADC_SAMPLETIME_55CYCLES_5;
    HAL_ADC_ConfigChannel(&hadc1, &ch);
    HAL_ADCEx_Calibration_Start(&hadc1);
}

static void TIM2_Init(void)
{
    __HAL_RCC_TIM2_CLK_ENABLE();
    htim2.Instance               = TIM2;
    htim2.Init.Prescaler         = 7;
    htim2.Init.CounterMode       = TIM_COUNTERMODE_UP;
    htim2.Init.Period            = 999;
    htim2.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    HAL_TIM_Base_Init(&htim2);

}

static void GPIO_Init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    LED_GPIO_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};
    gpio.Pin  = ADC_PIN;
    gpio.Mode = GPIO_MODE_ANALOG;
    gpio.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(ADC_PORT, &gpio);

    gpio.Pin  = LED_PIN;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    HAL_GPIO_Init(LED_GPIO_PORT, &gpio);
    HAL_GPIO_WritePin(LED_GPIO_PORT, LED_PIN, GPIO_PIN_SET);

    /* PA1 按键：内部上拉，按下为低 */
    gpio.Pin  = GPIO_PIN_1;
    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(GPIOA, &gpio);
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

void SysTick_Handler(void)
{
    HAL_IncTick();
}

void Error_Handler(void)
{
    __disable_irq();
    while (1) {}
}

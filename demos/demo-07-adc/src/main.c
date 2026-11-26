/**
 * demo-07-adc：ADC1_IN0 轮询采样 + 串口三列输出
 *
 * PA0 接电位器滑动端（0..3.3 V）。
 * 主循环用 HAL_GetTick 每 1 ms 采样一次，不依赖 NVIC/TIM 中断。
 * 每 100 个采样（100 ms）打印一行：时间戳、原始码值、换算电压（mV）。
 * 12 位 ADC，参考电压按 3.3 V 计算；不使用 DMA。
 */
#include "main.h"

#include <stdio.h>

static ADC_HandleTypeDef hadc1;
static TIM_HandleTypeDef htim2;
static UART_HandleTypeDef huart1;

static volatile uint8_t g_sample_flag = 0;
static volatile uint32_t g_sample_ticks = 0;

static void SystemClock_Config(void);
static void GPIO_Init(void);
static void USART1_Init(void);
static void TIM2_Init(void);
static void ADC1_Init(void);
static uint32_t ADC_ReadRaw(void);

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    GPIO_Init();
    USART1_Init();
    ADC1_Init();

    printf("\r\n[demo-07] ADC1_IN0 polling @ 1 kHz, Vref=3.3 V\r\n");
    printf("[demo-07] columns: t_ms raw mv\r\n");

    uint32_t sample_count = 0;
    uint32_t last_raw = 0;
    uint32_t last_mv = 0;
    uint32_t last_tick = 0;
    uint32_t last_sample = HAL_GetTick();

    while (1)
    {
        uint32_t tick = HAL_GetTick();
        if ((uint32_t)(tick - last_sample) < 1U)
        {
            continue;
        }
        last_sample = tick;

        last_raw = ADC_ReadRaw();
        last_mv = (last_raw * 3300U + 2047U) / 4095U;
        last_tick = tick;
        sample_count++;

        /* 1 kHz 采样，10 Hz 打印；串口 115200 足够 */
        if (sample_count >= 100U)
        {
            sample_count = 0;
            printf("[demo-07] %lu %lu %lu\r\n",
                   (unsigned long)last_tick, (unsigned long)last_raw,
                   (unsigned long)last_mv);
        }
    }
}

static uint32_t ADC_ReadRaw(void)
{
    uint32_t raw = 0;
    if (HAL_ADC_Start(&hadc1) == HAL_OK)
    {
        if (HAL_ADC_PollForConversion(&hadc1, 2) == HAL_OK)
        {
            raw = HAL_ADC_GetValue(&hadc1);
        }
        HAL_ADC_Stop(&hadc1);
    }
    return raw;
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
    if (HAL_ADC_Init(&hadc1) != HAL_OK)
    {
        Error_Handler();
    }

    ADC_ChannelConfTypeDef channel = {0};
    channel.Channel      = ADC_CHANNEL;
    channel.Rank         = ADC_REGULAR_RANK_1;
    channel.SamplingTime = ADC_SAMPLETIME_55CYCLES_5;
    if (HAL_ADC_ConfigChannel(&hadc1, &channel) != HAL_OK)
    {
        Error_Handler();
    }

    /* ADC 校准必须在启动转换前完成 */
    if (HAL_ADCEx_Calibration_Start(&hadc1) != HAL_OK)
    {
        Error_Handler();
    }
}

static void TIM2_Init(void)
{
    __HAL_RCC_TIM2_CLK_ENABLE();

    htim2.Instance               = TIM2;
    htim2.Init.Prescaler         = 7;     /* 8 MHz / 8 = 1 MHz */
    htim2.Init.CounterMode       = TIM_COUNTERMODE_UP;
    htim2.Init.Period            = 999;   /* 1 MHz / 1000 = 1 kHz */
    htim2.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    if (HAL_TIM_Base_Init(&htim2) != HAL_OK)
    {
        Error_Handler();
    }

    HAL_NVIC_SetPriority(TIM2_IRQn, 2, 0);
    HAL_NVIC_EnableIRQ(TIM2_IRQn);
    if (HAL_TIM_Base_Start_IT(&htim2) != HAL_OK)
    {
        Error_Handler();
    }
}

static void GPIO_Init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    LED_GPIO_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};

    /* PA0 模拟输入 */
    gpio.Pin  = ADC_PIN;
    gpio.Mode = GPIO_MODE_ANALOG;
    gpio.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(ADC_PORT, &gpio);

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

void TIM2_IRQHandler(void)
{
    HAL_TIM_IRQHandler(&htim2);
}

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM2)
    {
        g_sample_ticks++;
        g_sample_flag = 1;
    }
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

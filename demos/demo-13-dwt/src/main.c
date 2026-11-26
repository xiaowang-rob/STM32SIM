/**
 * demo-13-dwt（Wokwi 裸机可运行版）
 *
 * Wokwi Blue Pill 的 EXTI/NVIC 中断投递不可靠，本 demo 用 DWT->CYCCNT
 * 测量“直接函数调用”与“多一层 HAL 风格转发”的周期开销：
 *   主循环记录 CYCCNT，调用 measure_body()；函数第一行读 CYCCNT 求差。
 *   -DMEASURE_HAL 时多经过一层 hal_forward()，用于对比中间层开销。
 *
 * 真实板可把 measure_body() 换成 EXTI ISR 第一行，测量真正的 ISR 响应；
 * FreeRTOS 版 reference 见 freertos-reference/。
 */
#include "main.h"

#include <stdio.h>

static UART_HandleTypeDef huart1;

static volatile uint32_t g_start_cycles = 0;
static volatile uint32_t g_sum = 0;
static volatile uint32_t g_min = 0xFFFFFFFFUL;
static volatile uint32_t g_max = 0;
static volatile uint32_t g_count = 0;

static void SystemClock_Config(void);
static void GPIO_Init(void);
static void USART1_Init(void);
static void DWT_Init(void);
static void measure_body(void);

#ifdef MEASURE_HAL
static void hal_forward(void)
{
    measure_body();
}
#endif

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    GPIO_Init();
    USART1_Init();
    DWT_Init();

    printf("\r\n[demo-13] DWT function-call latency, mode=%s\r\n",
#ifdef MEASURE_HAL
           "HAL forward"
#else
           "direct"
#endif
    );
    printf("[demo-13] CPU=%lu Hz, CYCCNTENA=%lu\r\n",
           (unsigned long)SystemCoreClock,
           (unsigned long)((DWT->CTRL & DWT_CTRL_CYCCNTENA_Msk) ? 1U : 0U));

    while (1)
    {
        for (uint32_t i = 0; i < 100U; i++)
        {
            g_start_cycles = DWT->CYCCNT;
#ifdef MEASURE_HAL
            hal_forward();
#else
            measure_body();
#endif
            HAL_Delay(1);
        }

        uint32_t count = g_count;
        if (count > 0U)
        {
            uint32_t avg = g_sum / count;
            printf("[demo-13] n=%lu min=%lu avg=%lu max=%lu cycles\r\n",
                   (unsigned long)count, (unsigned long)g_min,
                   (unsigned long)avg, (unsigned long)g_max);
        }

        __disable_irq();
        g_sum = 0;
        g_min = 0xFFFFFFFFUL;
        g_max = 0;
        g_count = 0;
        __enable_irq();
    }
}

static void measure_body(void)
{
    uint32_t now = DWT->CYCCNT;
    uint32_t latency = now - g_start_cycles;

    g_sum += latency;
    if (latency < g_min)
    {
        g_min = latency;
    }
    if (latency > g_max)
    {
        g_max = latency;
    }
    g_count++;
    HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_2);
}

static void DWT_Init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

static void GPIO_Init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    LED_GPIO_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};
    gpio.Pin   = GPIO_PIN_1 | GPIO_PIN_2;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOA, &gpio);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_1 | GPIO_PIN_2, GPIO_PIN_RESET);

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

void SysTick_Handler(void)
{
    HAL_IncTick();
}

void Error_Handler(void)
{
    __disable_irq();
    while (1) {}
}

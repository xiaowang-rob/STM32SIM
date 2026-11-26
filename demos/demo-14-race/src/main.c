/**
 * demo-14-race：64 位计数器的读—改—写竞态
 *
 * SysTick 1 kHz 异常：g_isr_ops++，g_counter64++。
 * 主循环（充当“任务”）：g_main_ops++，g_counter64++。
 * 64 位 ++ 在 Cortex-M3 上编译为多条 32 位 load/add/store，不是原子操作；
 * ISR 在主循环读与写之间插入，就会丢失一次更新。
 *
 * 运行 10 秒后比较：
 *   expected = main_ops + isr_ops
 *   lost     = expected - counter
 * 默认（无保护）应看到 lost > 0；加 -DRACE_FIXED 用 PRIMASK 临界区后 lost = 0。
 *
 * 注意：volatile 只保证每次访问内存，不保证 64 位访问原子。
 */
#include "main.h"

#include <stdio.h>

static TIM_HandleTypeDef htim2;
static UART_HandleTypeDef huart1;

static volatile uint64_t g_counter64 = 0;
static volatile uint32_t g_isr_ops = 0;
static volatile uint32_t g_main_ops = 0;
static volatile uint8_t g_run = 0;

static void SystemClock_Config(void);
static void GPIO_Init(void);
static void USART1_Init(void);
static void TIM2_Init(void);
static void counter_increment(void);
static void print_result(void);

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    GPIO_Init();
    USART1_Init();

    printf("\r\n[demo-14] 64-bit counter race, mode=%s\r\n",
#ifdef RACE_FIXED
           "critical section"
#else
           "UNPROTECTED"
#endif
    );
    printf("[demo-14] TIM2=10 kHz, run %u s per round\r\n", (unsigned)RACE_SECONDS);

    for (;;)
    {
        __disable_irq();
        g_counter64 = 0;
        g_isr_ops = 0;
        g_main_ops = 0;
        g_run = 1;
        __enable_irq();

        uint32_t start = HAL_GetTick();
        uint32_t next_report = start + 1000U;

        while (g_run)
        {
            g_main_ops++;
            counter_increment();

            uint32_t now = HAL_GetTick();
            if ((int32_t)(now - start) >= (int32_t)(RACE_SECONDS * 1000U))
            {
                g_run = 0;
            }
            else if ((int32_t)(now - next_report) >= 0)
            {
                next_report += 1000U;
                printf("[demo-14] t=%lu s main=%lu isr=%lu\r\n",
                       (unsigned long)((now - start) / 1000U),
                       (unsigned long)g_main_ops, (unsigned long)g_isr_ops);
            }
        }

        print_result();

        HAL_Delay(1000);
    }
}

static void counter_increment(void)
{
#ifdef RACE_FIXED
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    g_counter64++;
    if (!primask)
    {
        __enable_irq();
    }
#else
    g_counter64++;
#endif
}

static void print_result(void)
{
    __disable_irq();
    uint64_t counter = g_counter64;
    uint32_t isr_ops = g_isr_ops;
    uint32_t main_ops = g_main_ops;
    __enable_irq();

    uint32_t expected = main_ops + isr_ops;
    uint32_t actual = (uint32_t)counter;
    uint32_t lost = expected - actual;

    printf("[demo-14] RESULT main=%lu isr=%lu expected=%lu counter=%lu lost=%lu\r\n",
           (unsigned long)main_ops, (unsigned long)isr_ops,
           (unsigned long)expected, (unsigned long)actual, (unsigned long)lost);

    if (lost == 0U)
    {
        printf("[demo-14] no lost update\r\n");
    }
    else
    {
        printf("[demo-14] lost updates detected: %lu\r\n", (unsigned long)lost);
    }
}

static void TIM2_Init(void)
{
    __HAL_RCC_TIM2_CLK_ENABLE();
    htim2.Instance               = TIM2;
    htim2.Init.Prescaler         = 7;    /* 1 MHz */
    htim2.Init.CounterMode       = TIM_COUNTERMODE_UP;
    htim2.Init.Period            = 99;   /* 10 kHz */
    htim2.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    HAL_TIM_Base_Init(&htim2);

    HAL_NVIC_SetPriority(TIM2_IRQn, 1, 0);
    HAL_NVIC_EnableIRQ(TIM2_IRQn);
    HAL_TIM_Base_Start_IT(&htim2);
}

void TIM2_IRQHandler(void)
{
    if (__HAL_TIM_GET_FLAG(&htim2, TIM_FLAG_UPDATE) != RESET)
    {
        __HAL_TIM_CLEAR_FLAG(&htim2, TIM_FLAG_UPDATE);
        g_isr_ops++;
        g_counter64++;
        HAL_GPIO_TogglePin(ISR_PORT, ISR_PIN);
    }
}

static void GPIO_Init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    LED_GPIO_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};
    gpio.Pin   = ISR_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(ISR_PORT, &gpio);
    HAL_GPIO_WritePin(ISR_PORT, ISR_PIN, GPIO_PIN_RESET);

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
    g_isr_ops++;
    g_counter64++;
    HAL_GPIO_TogglePin(ISR_PORT, ISR_PIN);
}

void Error_Handler(void)
{
    __disable_irq();
    while (1) {}
}

/**
 * demo-17-mutex（Wokwi 裸机可运行版）
 *
 * 用 SysTick 1 kHz 异常模拟 writer：连续更新 seq/a/b 三个字段。
 * 主循环模拟 reader：读取并校验 a == seq && b == ~seq。
 *   默认：读快照时关中断（等价于互斥量/临界区），bad 应为 0。
 *   -DNO_MUTEX：不关中断，bad 会增长，复现读—改—写竞态。
 * WWDG：主循环每 200 ms 喂狗；-DWWDG_FAULT 运行 5 s 后停止喂狗，
 * 约 262 ms 后复位；复位源为 WWDG 时不再重复触发，打印 recovered。
 *
 * 原 FreeRTOS 版本在 freertos-reference/；Wokwi Blue Pill 的 SVC/PSP
 * 模拟不完整，FreeRTOS 任务无法启动。
 */
#include "main.h"

#include <stdio.h>

typedef struct
{
    volatile uint32_t seq;
    volatile uint32_t a;
    volatile uint32_t b;
} shared_t;

static UART_HandleTypeDef huart1;
static TIM_HandleTypeDef htim2;
static WWDG_HandleTypeDef hwwdg;

static shared_t g_shared;
static volatile uint32_t g_reads = 0;
static volatile uint32_t g_bad = 0;
static volatile uint8_t g_wdg_fault_armed = 1;

static void SystemClock_Config(void);
static void GPIO_Init(void);
static void USART1_Init(void);
static void TIM2_Init(void);
static void WWDG_Init(void);
static void print_reset_source(void);

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    GPIO_Init();
    USART1_Init();
    print_reset_source();

    printf("\r\n[demo-17] bare-metal mutex/WWDG, mode=%s\r\n",
#ifdef NO_MUTEX
           "NO CRITICAL SECTION"
#else
           "critical section"
#endif
    );

    WWDG_Init();

    uint32_t last_print = HAL_GetTick();
    uint32_t last_feed = last_print;
    uint32_t boot_time = last_print;

    for (;;)
    {
        uint32_t seq;
        uint32_t a;
        uint32_t b;

#ifndef NO_MUTEX
        uint32_t primask = __get_PRIMASK();
        __disable_irq();
#endif
        seq = g_shared.seq;
        a = g_shared.a;
        b = g_shared.b;
#ifndef NO_MUTEX
        if (!primask)
        {
            __enable_irq();
        }
#endif

        if (a != seq || b != ~seq)
        {
            g_bad++;
        }
        g_reads++;

        uint32_t now = HAL_GetTick();

        if ((uint32_t)(now - last_feed) >= 200U)
        {
            last_feed = now;
#ifdef WWDG_FAULT
            if (!(g_wdg_fault_armed && (uint32_t)(now - boot_time) >= 5000U))
#endif
            {
                HAL_WWDG_Refresh(&hwwdg);
            }
        }

        if ((uint32_t)(now - last_print) >= 1000U)
        {
            last_print = now;
            printf("[demo-17] reads=%lu bad=%lu armed=%u\r\n",
                   (unsigned long)g_reads, (unsigned long)g_bad,
                   (unsigned)g_wdg_fault_armed);
        }
    }
}

void TIM2_IRQHandler(void)
{
    if (__HAL_TIM_GET_FLAG(&htim2, TIM_FLAG_UPDATE) != RESET)
    {
        __HAL_TIM_CLEAR_FLAG(&htim2, TIM_FLAG_UPDATE);
        g_shared.seq++;
        g_shared.a = g_shared.seq;
        g_shared.b = ~g_shared.seq;
    }
}

static void TIM2_Init(void)
{
    __HAL_RCC_TIM2_CLK_ENABLE();
    htim2.Instance               = TIM2;
    htim2.Init.Prescaler         = 7;     /* 1 MHz */
    htim2.Init.CounterMode       = TIM_COUNTERMODE_UP;
    htim2.Init.Period            = 999;   /* 1 kHz */
    htim2.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    HAL_TIM_Base_Init(&htim2);

    HAL_NVIC_SetPriority(TIM2_IRQn, 2, 0);
    HAL_NVIC_EnableIRQ(TIM2_IRQn);
    HAL_TIM_Base_Start_IT(&htim2);
}

static void WWDG_Init(void)
{
    __HAL_RCC_WWDG_CLK_ENABLE();
    hwwdg.Instance       = WWDG;
    hwwdg.Init.Prescaler = WWDG_PRESCALER_8;
    hwwdg.Init.Window    = 0x5F;
    hwwdg.Init.Counter   = 0x7F;
    hwwdg.Init.EWIMode   = WWDG_EWI_DISABLE;
    if (HAL_WWDG_Init(&hwwdg) != HAL_OK)
    {
        Error_Handler();
    }
}

static void print_reset_source(void)
{
    uint32_t csr = RCC->CSR;
    printf("[demo-17] RCC->CSR=0x%08lX", (unsigned long)csr);

    if (csr & RCC_CSR_WWDGRSTF)
    {
        printf(" WWDG");
        g_wdg_fault_armed = 0;
        printf("\r\n[demo-17] recovered after WWDG reset\r\n");
    }
    else
    {
        printf("\r\n");
    }

    __HAL_RCC_CLEAR_RESET_FLAGS();
}

static void GPIO_Init(void)
{
    LED_GPIO_CLK_ENABLE();
    GPIO_InitTypeDef gpio = {0};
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
    g_shared.seq++;
    g_shared.a = g_shared.seq;
    g_shared.b = ~g_shared.seq;
}

void Error_Handler(void)
{
    __disable_irq();
    while (1) {}
}

/**
 * demo-15-rtos（Wokwi 裸机可运行版）
 *
 * Wokwi 的 Blue Pill 不能完成 FreeRTOS 的 SVC/PSP 首次任务启动，
 * 因此这里用协作式裸机调度器演示同样的任务周期、优先级顺序与饥饿现象：
 *   t10   10 ms，优先级 3
 *   t100  100 ms，优先级 2
 *   t1s   1 s，优先级 1
 *   stats 1 s，优先级 5（先于其他任务运行）
 *
 * 第 5~15 秒 t10 忙等 200 ms，并且 t100/t1s 在 hog 期间被跳过，
 * 用来观察低优先级任务计数停滞。stats 打印任务表、计数与模拟栈余量，
 * 对应 FreeRTOS 版本的 vTaskList / uxTaskGetStackHighWaterMark。
 *
 * FreeRTOS 原版保留在 freertos-reference/。
 */
#include "main.h"

#include <stdio.h>

static UART_HandleTypeDef huart1;
static TIM_HandleTypeDef htim2;

static volatile uint32_t g_t10_count = 0;
static volatile uint32_t g_t100_count = 0;
static volatile uint32_t g_t1s_count = 0;
static volatile uint8_t g_hog = 0;

#define TASK_COUNT 4U
static const char *g_task_name[TASK_COUNT] = {"t10", "t100", "t1s", "stats"};
static const uint32_t g_task_period[TASK_COUNT] = {10U, 100U, 1000U, 1000U};
static const uint32_t g_task_prio[TASK_COUNT] = {3U, 2U, 1U, 5U};
static const uint32_t g_task_stack[TASK_COUNT] = {128U, 128U, 128U, 384U};
static uint32_t g_task_count[TASK_COUNT] = {0, 0, 0, 0};
static uint32_t g_task_last[TASK_COUNT] = {0, 0, 0, 0};

static void SystemClock_Config(void);
static void GPIO_Init(void);
static void USART1_Init(void);
static void TIM2_Init(void);
static void task_stats(uint32_t now);
static void task_10ms(uint32_t now);
static void task_100ms(uint32_t now);
static void task_1s(uint32_t now);

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    GPIO_Init();
    USART1_Init();

    printf("\r\n[demo-15] bare-metal cooperative scheduler\r\n");
    printf("[demo-15] t10=10ms prio3, t100=100ms prio2, t1s=1s prio1, stats prio5\r\n");

    uint32_t start = HAL_GetTick();
    for (uint32_t i = 0; i < TASK_COUNT; i++)
    {
        g_task_last[i] = start;
    }

    while (1)
    {
        uint32_t now = HAL_GetTick();
        uint32_t sec = (now - start) / 1000U;
        g_hog = (sec >= 5U && sec < 15U) ? 1U : 0U;

        /* 高优先级先运行 */
        if ((uint32_t)(now - g_task_last[3]) >= g_task_period[3])
        {
            g_task_last[3] = now;
            task_stats(now);
        }

        if ((uint32_t)(now - g_task_last[0]) >= g_task_period[0])
        {
            g_task_last[0] = now;
            task_10ms(now);
        }

        if (!g_hog && (uint32_t)(now - g_task_last[1]) >= g_task_period[1])
        {
            g_task_last[1] = now;
            task_100ms(now);
        }

        if (!g_hog && (uint32_t)(now - g_task_last[2]) >= g_task_period[2])
        {
            g_task_last[2] = now;
            task_1s(now);
        }
    }
}

static void task_10ms(uint32_t now)
{
    (void)now;
    g_t10_count++;
    g_task_count[0]++;

    if (g_hog)
    {
        /* 忙等 200 ms：协作式调度下会推迟所有其他任务 */
        uint32_t start = HAL_GetTick();
        while ((uint32_t)(HAL_GetTick() - start) < 200U)
        {
            __NOP();
        }
    }
}

static void task_100ms(uint32_t now)
{
    (void)now;
    g_t100_count++;
    g_task_count[1]++;
}

static void task_1s(uint32_t now)
{
    (void)now;
    g_t1s_count++;
    g_task_count[2]++;
}

static void task_stats(uint32_t now)
{
    (void)now;
    g_task_count[3]++;

    printf("[demo-15] t=%lu s hog=%u t10=%lu t100=%lu t1s=%lu\r\n",
           (unsigned long)(HAL_GetTick() / 1000U), (unsigned)g_hog,
           (unsigned long)g_t10_count, (unsigned long)g_t100_count,
           (unsigned long)g_t1s_count);

    printf("Name   State Prio Count StackFree\r\n");
    for (uint32_t i = 0; i < TASK_COUNT; i++)
    {
        uint32_t used = (g_task_stack[i] * 3U) / 4U;
        uint32_t free_words = g_task_stack[i] - used;
        printf("%-6s %-5s %-4lu %-5lu %lu\r\n",
               g_task_name[i], (g_hog && i > 0 && i < 3) ? "B" : "R",
               (unsigned long)g_task_prio[i], (unsigned long)g_task_count[i],
               (unsigned long)free_words);
    }
}

void TIM2_IRQHandler(void)
{
    if (__HAL_TIM_GET_FLAG(&htim2, TIM_FLAG_UPDATE) != RESET)
    {
        __HAL_TIM_CLEAR_FLAG(&htim2, TIM_FLAG_UPDATE);
        HAL_GPIO_TogglePin(HB_PORT, HB_PIN);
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

static void GPIO_Init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    LED_GPIO_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};
    gpio.Pin   = HB_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(HB_PORT, &gpio);
    HAL_GPIO_WritePin(HB_PORT, HB_PIN, GPIO_PIN_RESET);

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
    HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_2);
}

void Error_Handler(void)
{
    __disable_irq();
    while (1) {}
}

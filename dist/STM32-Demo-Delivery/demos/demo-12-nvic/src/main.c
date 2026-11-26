/**
 * demo-12-nvic（Wokwi 裸机可运行版）
 *
 * Wokwi Blue Pill 的 NVIC 中断投递不可靠，不能可靠演示两个 TIM 抢占。
 * 本 demo 用 SysTick（Cortex-M3 核心异常）作为“高优先级中断”，主循环忙等
 * 作为“低优先级任务”：
 *   - SysTick 每 1 ms 翻转 PA3；
 *   - 主循环每 10 ms 拉高 PA2，忙等约 200 µs，再拉低 PA2。
 * 逻辑分析仪上可看到 PA3 在 PA2 高电平期间翻转（核心异常抢占主循环）。
 *
 * 真实板可改回两个 TIM 中断并按抢占优先级观察嵌套；原 FreeRTOS 参考在
 * freertos-reference/。
 */
#include "main.h"

#include <stdio.h>

static UART_HandleTypeDef huart1;
static volatile uint32_t g_systick_count = 0;
static volatile uint32_t g_loop_count = 0;

static void SystemClock_Config(void);
static void GPIO_Init(void);
static void USART1_Init(void);

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    GPIO_Init();
    USART1_Init();

    printf("\r\n[demo-12] SysTick preempts main loop (Wokwi fallback)\r\n");
    printf("[demo-12] SysTick 1 kHz -> PA3, main busy 200 us -> PA2\r\n");

    uint32_t last = HAL_GetTick();

    while (1)
    {
        uint32_t now = HAL_GetTick();
        if ((uint32_t)(now - last) >= 10U)
        {
            last = now;
            g_loop_count++;

            HAL_GPIO_WritePin(GPIOA, GPIO_PIN_2, GPIO_PIN_SET);
            for (volatile uint32_t i = 0; i < 400U; i++) {}
            HAL_GPIO_WritePin(GPIOA, GPIO_PIN_2, GPIO_PIN_RESET);
        }

        if ((uint32_t)(now % 1000U) < 2U)
        {
            printf("[demo-12] systick=%lu loop=%lu\r\n",
                   (unsigned long)g_systick_count, (unsigned long)g_loop_count);
            HAL_Delay(2);
        }
    }
}

void SysTick_Handler(void)
{
    HAL_IncTick();
    g_systick_count++;
    HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_3);
}

static void GPIO_Init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    LED_GPIO_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};
    gpio.Pin   = GPIO_PIN_2 | GPIO_PIN_3;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOA, &gpio);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_2 | GPIO_PIN_3, GPIO_PIN_RESET);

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

void Error_Handler(void)
{
    __disable_irq();
    while (1) {}
}

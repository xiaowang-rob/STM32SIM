/**
 * demo-05-exti：PA3 下降沿轮询（Wokwi NVIC 中断兜底），主循环置标志
 *
 * PA3 按键（内部上拉，按下接地）产生下降沿。
 * 轮询检测到下降沿时只做三件极短的事：原始边沿计数、置标志、翻转 PA2。
 * 消抖、计数确认和 printf 全部在主循环完成。
 */
#include "main.h"

#include <stdio.h>

static UART_HandleTypeDef huart1;

/* ISR 与主循环共享，必须 volatile */
static volatile uint32_t g_exti_edges = 0;
static volatile uint8_t g_exti_flag = 0;
static volatile uint32_t g_exti_tick = 0;

static uint32_t g_press_count = 0;
static uint32_t g_last_accept_tick = 0;

static void SystemClock_Config(void);
static void GPIO_Init(void);
static void USART1_Init(void);
static void EXTI3_Init(void);
static void button_poll(void);
static void App_ProcessEXTI(void);

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    GPIO_Init();
    USART1_Init();
    EXTI3_Init();

    printf("\r\n[demo-05] EXTI3 falling edge, ISR sets flag only\r\n");
    printf("[demo-05] press PA3, debounce window = 50 ms\r\n");

    while (1)
    {
        button_poll();
        App_ProcessEXTI();
        HAL_Delay(1);
    }
}

/* Wokwi Blue Pill 的 NVIC 中断投递不可靠，改为主循环轮询 PA3 下降沿 */
static void button_poll(void)
{
    static uint8_t last_level = 1;
    uint8_t level = (HAL_GPIO_ReadPin(BTN_PORT, BTN_PIN) == GPIO_PIN_SET) ? 1U : 0U;

    if (last_level && !level)
    {
        g_exti_edges++;
        g_exti_tick = HAL_GetTick();
        g_exti_flag = 1;
        HAL_GPIO_TogglePin(EXT_LED_PORT, EXT_LED_PIN);
    }
    last_level = level;
}

static void App_ProcessEXTI(void)
{
    if (!g_exti_flag)
    {
        return;
    }

    uint32_t tick;
    uint32_t edges;
    __disable_irq();
    g_exti_flag = 0;
    tick = g_exti_tick;
    edges = g_exti_edges;
    __enable_irq();

    /* 软件消抖：50 ms 内只接受一次有效按压 */
    if ((int32_t)(tick - g_last_accept_tick) < 50)
    {
        return;
    }
    g_last_accept_tick = tick;
    g_press_count++;

    printf("[demo-05] press=%lu edges=%lu t=%lu ms\r\n",
           (unsigned long)g_press_count, (unsigned long)edges, (unsigned long)tick);
}

static void GPIO_Init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    LED_GPIO_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};

    gpio.Pin   = EXT_LED_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(EXT_LED_PORT, &gpio);
    HAL_GPIO_WritePin(EXT_LED_PORT, EXT_LED_PIN, GPIO_PIN_RESET);

    gpio.Pin  = LED_PIN;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    HAL_GPIO_Init(LED_GPIO_PORT, &gpio);
    HAL_GPIO_WritePin(LED_GPIO_PORT, LED_PIN, GPIO_PIN_SET);
}

static void EXTI3_Init(void)
{
    __HAL_RCC_AFIO_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};
    gpio.Pin  = BTN_PIN;
    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(BTN_PORT, &gpio);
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

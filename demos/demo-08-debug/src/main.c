/**
 * demo-08-debug：在 demo-06 上练习 VS Code + GDB + Wokwi 调试
 *
 * 时钟：HSI 8 MHz，APB1 不分频，TIM2/TIM3 计数时钟 8 MHz。
 *   TIM2: PSC = 7, ARR = 999 -> 8 MHz / 8 / 1000 = 1 kHz 更新中断
 *   TIM3: PSC = 7, ARR = 999 -> 1 kHz PWM，占空比 = CCR / (ARR + 1)
 * PA1 在 TIM2 中断里翻转，边沿间隔 1 ms，供逻辑分析仪核对 1 kHz。
 * PA6 输出 PWM，占空比 0 -> 100% -> 0 往返。
 *
 * 调试建议：在 TIM2_IRQHandler / HAL_TIM_PeriodElapsedCallback 处下断点，
 * Watch g_ms_ticks、g_isr_count、htim2.Instance->CNT，并在 SVD 中查看 TIM2 寄存器。
 */
#include "main.h"

#include <stdio.h>

static TIM_HandleTypeDef htim2;
static TIM_HandleTypeDef htim3;
static UART_HandleTypeDef huart1;

static volatile uint32_t g_ms_ticks = 0;
/* 供 GDB Watch 观察的中断计数 */
volatile uint32_t g_isr_count = 0;
static uint32_t g_duty = 0;   /* 0..100 */
static int8_t g_dir = 1;
static uint32_t g_last_update = 0;
static uint32_t g_last_print = 0;

static void SystemClock_Config(void);
static void GPIO_Init(void);
static void USART1_Init(void);
static void TIM2_Init(void);
static void TIM3_PWM_Init(void);
static void App_SetDuty(uint32_t duty);

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    GPIO_Init();
    USART1_Init();
    TIM3_PWM_Init();

    printf("\r\n[demo-08] GDB debugging demo, TIM2 1 kHz ISR\r\n");
    printf("[demo-08] set breakpoint at HAL_TIM_PeriodElapsedCallback\r\n");

    App_SetDuty(0);

    while (1)
    {
        uint32_t now = HAL_GetTick();

        /* 每 20 ms 改变 1% 占空比 */
        if ((int32_t)(now - g_last_update) >= 20)
        {
            g_last_update = now;
            int32_t next = (int32_t)g_duty + g_dir;
            if (next >= 100)
            {
                next = 100;
                g_dir = -1;
            }
            else if (next <= 0)
            {
                next = 0;
                g_dir = 1;
            }
            g_duty = (uint32_t)next;
            App_SetDuty(g_duty);
        }

        /* 每 200 ms 打印一次，避免串口拥塞 */
        if ((int32_t)(now - g_last_print) >= 200)
        {
            g_last_print = now;
            printf("[demo-08] t=%lu ms isr=%lu duty=%lu%% CCR=%lu\r\n",
                   (unsigned long)HAL_GetTick(), (unsigned long)g_isr_count,
                   (unsigned long)g_duty,
                   (unsigned long)__HAL_TIM_GET_COMPARE(&htim3, TIM_CHANNEL_1));
        }
    }
}

static void App_SetDuty(uint32_t duty)
{
    if (duty > 100)
    {
        duty = 100;
    }
    uint32_t ccr = (duty * 1000U) / 100U;
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, ccr);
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

static void TIM3_PWM_Init(void)
{
    __HAL_RCC_TIM3_CLK_ENABLE();

    htim3.Instance               = TIM3;
    htim3.Init.Prescaler         = 7;
    htim3.Init.CounterMode       = TIM_COUNTERMODE_UP;
    htim3.Init.Period            = 999;
    htim3.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    if (HAL_TIM_PWM_Init(&htim3) != HAL_OK)
    {
        Error_Handler();
    }

    TIM_OC_InitTypeDef oc = {0};
    oc.OCMode     = TIM_OCMODE_PWM1;
    oc.Pulse      = 0;
    oc.OCPolarity = TIM_OCPOLARITY_HIGH;
    oc.OCFastMode = TIM_OCFAST_DISABLE;
    if (HAL_TIM_PWM_ConfigChannel(&htim3, &oc, TIM_CHANNEL_1) != HAL_OK)
    {
        Error_Handler();
    }

    if (HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_1) != HAL_OK)
    {
        Error_Handler();
    }
}

static void GPIO_Init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    LED_GPIO_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};

    /* PA1：1 kHz 心跳观测脚 */
    gpio.Pin   = HEARTBEAT_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(HEARTBEAT_PORT, &gpio);

    /* PA6：TIM3_CH1 复用推挽 */
    gpio.Pin   = PWM_PIN;
    gpio.Mode  = GPIO_MODE_AF_PP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(PWM_PORT, &gpio);

    /* PC13 板载 LED 随 PWM 低速闪烁，仅作运行指示 */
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
        g_ms_ticks++;
        g_isr_count++;
        HAL_GPIO_TogglePin(HEARTBEAT_PORT, HEARTBEAT_PIN);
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
    g_ms_ticks++;
    g_isr_count++;
    HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_1);
}

void Error_Handler(void)
{
    __disable_irq();
    while (1) {}
}

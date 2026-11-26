/**
 * demo-26c-freq：TIM2_CH1 输入捕获频率计（FreeRTOS）
 *
 * PA0 接 wokwi-clock-generator 的 CLK（默认 1 kHz，可改 10k）。
 * TIM2 以 1 MHz 计数（PSC=7），CH1 上升沿捕获：
 *   ISR 读取 CCR1 -> 队列 -> 计算任务
 *   周期 = (cur - prev) & 0xFFFF 微秒，频率 = 1e6 / 周期
 * 统计任务每秒打印瞬时频率、平均频率、周期与边沿数。
 * 串口命令：reset | help。
 */
#include "main.h"

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"

#include <stdio.h>
#include <string.h>

extern void xPortSysTickHandler(void);

static UART_HandleTypeDef huart1;
static TIM_HandleTypeDef htim2;

static QueueHandle_t g_cap_queue;
static QueueHandle_t g_cmd_queue;

static volatile uint8_t g_rx_byte;
static volatile uint32_t g_freq = 0;
static volatile uint32_t g_period_us = 0;
static volatile uint32_t g_edges = 0;
static volatile uint32_t g_sum = 0;
static volatile uint32_t g_count = 0;
static volatile uint32_t g_cap_overflow = 0;

static void SystemClock_Config(void);
static void GPIO_Init(void);
static void USART1_Init(void);
static void TIM2_IC_Init(void);
static void TaskCalc(void *argument);
static void TaskStats(void *argument);
static void TaskCmd(void *argument);

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    NVIC_SetPriorityGrouping(NVIC_PRIORITYGROUP_4);
    GPIO_Init();
    USART1_Init();
    TIM2_IC_Init();

    printf("\r\n[demo-26c] frequency counter: TIM2_CH1 input capture on PA0\r\n");

    g_cap_queue = xQueueCreate(CAP_QUEUE_LEN, sizeof(uint32_t));
    g_cmd_queue = xQueueCreate(32, sizeof(uint8_t));
    if (g_cap_queue == NULL || g_cmd_queue == NULL)
    {
        Error_Handler();
    }

    xTaskCreate(TaskCalc, "calc", 192, NULL, 3, NULL);
    xTaskCreate(TaskStats, "stats", 192, NULL, 2, NULL);
    xTaskCreate(TaskCmd, "cmd", 256, NULL, 1, NULL);

    vTaskStartScheduler();
    Error_Handler();
    return 0;
}

static void TaskCalc(void *argument)
{
    (void)argument;
    uint32_t prev = 0;
    uint8_t valid = 0;

    /* 调度器已运行，再启动捕获中断，避免在启动前调用 FromISR API */
    HAL_TIM_IC_Start_IT(&htim2, TIM_CHANNEL_1);

    for (;;)
    {
        uint32_t cur;
        if (xQueueReceive(g_cap_queue, &cur, portMAX_DELAY) != pdTRUE)
        {
            continue;
        }

        g_edges++;
        if (valid)
        {
            uint32_t diff = (cur - prev) & 0xFFFFU;
            if (diff > 0U)
            {
                g_period_us = diff;
                g_freq = TIMER_TICK_HZ / diff;
                g_sum += g_freq;
                g_count++;
            }
        }
        prev = cur;
        valid = 1;
    }
}

static void TaskStats(void *argument)
{
    (void)argument;
    TickType_t last = xTaskGetTickCount();

    for (;;)
    {
        uint32_t count = g_count;
        uint32_t avg = (count > 0U) ? (g_sum / count) : 0U;

        printf("[demo-26c] freq=%lu Hz period=%lu us avg=%lu Hz edges=%lu\r\n",
               (unsigned long)g_freq, (unsigned long)g_period_us,
               (unsigned long)avg, (unsigned long)g_edges);

        xTaskDelayUntil(&last, pdMS_TO_TICKS(1000));
    }
}

static void TaskCmd(void *argument)
{
    (void)argument;
    char line[24];
    uint32_t len = 0;
    uint8_t byte;

    HAL_UART_Receive_IT(&huart1, (uint8_t *)&g_rx_byte, 1);

    for (;;)
    {
        if (xQueueReceive(g_cmd_queue, &byte, portMAX_DELAY) != pdTRUE)
        {
            continue;
        }
        if (byte == '\r' || byte == '\n')
        {
            if (len > 0U)
            {
                line[len] = '\0';
                if (strcmp(line, "reset") == 0)
                {
                    taskENTER_CRITICAL();
                    g_sum = 0;
                    g_count = 0;
                    g_edges = 0;
                    taskEXIT_CRITICAL();
                    printf("[demo-26c] statistics reset\r\n");
                }
                else
                {
                    printf("[demo-26c] commands: reset | help\r\n");
                }
                len = 0;
            }
        }
        else if (len < sizeof(line) - 1U)
        {
            line[len++] = (char)byte;
        }
    }
}

static void TIM2_IC_Init(void)
{
    __HAL_RCC_TIM2_CLK_ENABLE();

    htim2.Instance               = TIM2;
    htim2.Init.Prescaler         = 7;       /* 1 MHz */
    htim2.Init.CounterMode       = TIM_COUNTERMODE_UP;
    htim2.Init.Period            = 0xFFFF;
    htim2.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    HAL_TIM_IC_Init(&htim2);

    TIM_IC_InitTypeDef ic = {0};
    ic.ICPolarity  = TIM_ICPOLARITY_RISING;
    ic.ICSelection = TIM_ICSELECTION_DIRECTTI;
    ic.ICPrescaler = TIM_ICPSC_DIV1;
    ic.ICFilter    = 0;
    HAL_TIM_IC_ConfigChannel(&htim2, &ic, TIM_CHANNEL_1);

    HAL_NVIC_SetPriority(TIM2_IRQn, 6, 0);
    HAL_NVIC_EnableIRQ(TIM2_IRQn);

}

void TIM2_IRQHandler(void)
{
    BaseType_t woken = pdFALSE;

    if (__HAL_TIM_GET_FLAG(&htim2, TIM_FLAG_CC1) != RESET)
    {
        __HAL_TIM_CLEAR_FLAG(&htim2, TIM_FLAG_CC1);
        uint32_t capture = HAL_TIM_ReadCapturedValue(&htim2, TIM_CHANNEL_1);
        if (xQueueSendFromISR(g_cap_queue, &capture, &woken) != pdTRUE)
        {
            g_cap_overflow++;
        }
    }

    portYIELD_FROM_ISR(woken);
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART1)
    {
        BaseType_t woken = pdFALSE;
        xQueueSendFromISR(g_cmd_queue, (const void *)&g_rx_byte, &woken);
        HAL_UART_Receive_IT(&huart1, (uint8_t *)&g_rx_byte, 1);
        portYIELD_FROM_ISR(woken);
    }
}

void USART1_IRQHandler(void)
{
    HAL_UART_IRQHandler(&huart1);
}

static void GPIO_Init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    LED_GPIO_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};
    gpio.Pin  = FREQ_IN_PIN;
    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(FREQ_IN_PORT, &gpio);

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

    HAL_NVIC_SetPriority(USART1_IRQn, 6, 0);
    HAL_NVIC_EnableIRQ(USART1_IRQn);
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
    xPortSysTickHandler();
}

void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
    (void)xTask;
    (void)pcTaskName;
    taskDISABLE_INTERRUPTS();
    for (;;) {}
}

void vApplicationMallocFailedHook(void)
{
    taskDISABLE_INTERRUPTS();
    for (;;) {}
}

void Error_Handler(void)
{
    __disable_irq();
    while (1) {}
}

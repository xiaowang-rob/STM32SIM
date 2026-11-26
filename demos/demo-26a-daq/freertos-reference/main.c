/**
 * demo-26a-daq：串口命令行数据采集器（FreeRTOS）
 *
 * 命令（USART1，115200，输入后回车）：
 *   start  - 开始 1 kHz ADC 采样
 *   stop   - 停止采样
 *   dump   - 回放最近 64 个样本
 *   help   - 帮助
 *
 * 数据流：TIM2 1 kHz ISR -> 任务通知 -> 采集任务读 ADC1_IN0 -> RAM 环形缓冲。
 * 命令流：USART1 RX ISR -> 字符队列 -> 命令任务组行 -> 解析。
 * 统计任务每秒打印运行状态、样本数与缓冲写指针。
 */
#include "main.h"

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void xPortSysTickHandler(void);

static UART_HandleTypeDef huart1;
static ADC_HandleTypeDef hadc1;
static TIM_HandleTypeDef htim2;

static QueueHandle_t g_cmd_queue;
static TaskHandle_t g_acq_task;

static volatile uint8_t g_rx_byte;
static volatile uint8_t g_running = 0;
static volatile uint32_t g_write_idx = 0;
static volatile uint32_t g_sample_count = 0;
static uint16_t g_ring[RING_SIZE];

static void SystemClock_Config(void);
static void GPIO_Init(void);
static void USART1_Init(void);
static void ADC1_Init(void);
static void TIM2_Init(void);
static void TaskAcq(void *argument);
static void TaskCmd(void *argument);
static void TaskStats(void *argument);
static uint16_t adc_read(void);
static void process_line(char *line);
static void print_help(void);

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    NVIC_SetPriorityGrouping(NVIC_PRIORITYGROUP_4);
    GPIO_Init();
    USART1_Init();
    ADC1_Init();
    TIM2_Init();

    printf("\r\n[demo-26a] DAQ: start/stop/dump/help\r\n");

    g_cmd_queue = xQueueCreate(64, sizeof(uint8_t));
    if (g_cmd_queue == NULL)
    {
        Error_Handler();
    }

    xTaskCreate(TaskAcq, "acq", 160, NULL, 3, &g_acq_task);
    xTaskCreate(TaskCmd, "cmd", 320, NULL, 2, NULL);
    xTaskCreate(TaskStats, "stats", 160, NULL, 1, NULL);

    vTaskStartScheduler();
    Error_Handler();
    return 0;
}

static void TaskAcq(void *argument)
{
    (void)argument;

    for (;;)
    {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        if (!g_running)
        {
            continue;
        }

        uint16_t sample = adc_read();

        taskENTER_CRITICAL();
        g_ring[g_write_idx % RING_SIZE] = sample;
        g_write_idx++;
        g_sample_count++;
        taskEXIT_CRITICAL();
    }
}

static void TaskCmd(void *argument)
{
    (void)argument;
    char line[40];
    uint32_t len = 0;
    uint8_t byte;

    /* 调度器已运行，启动接收中断并开启 TIM2 采样节拍 */
    HAL_UART_Receive_IT(&huart1, (uint8_t *)&g_rx_byte, 1);
    HAL_TIM_Base_Start_IT(&htim2);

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
                process_line(line);
                len = 0;
            }
            continue;
        }

        if (len < sizeof(line) - 1U)
        {
            line[len++] = (char)byte;
        }
    }
}

static void TaskStats(void *argument)
{
    (void)argument;
    TickType_t last = xTaskGetTickCount();

    for (;;)
    {
        printf("[demo-26a] t=%lu s running=%u samples=%lu write_idx=%lu heap=%lu\r\n",
               (unsigned long)(xTaskGetTickCount() / configTICK_RATE_HZ),
               (unsigned)g_running, (unsigned long)g_sample_count,
               (unsigned long)g_write_idx, (unsigned long)xPortGetFreeHeapSize());
        xTaskDelayUntil(&last, pdMS_TO_TICKS(1000));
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
        uint32_t end;
        uint32_t n = 0;

        taskENTER_CRITICAL();
        end = g_write_idx;
        uint32_t start = (end > 64U) ? (end - 64U) : 0U;
        n = end - start;
        for (uint32_t i = 0; i < n; i++)
        {
            buf[i] = g_ring[(start + i) % RING_SIZE];
        }
        taskEXIT_CRITICAL();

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

void TIM2_IRQHandler(void)
{
    BaseType_t woken = pdFALSE;
    if (__HAL_TIM_GET_FLAG(&htim2, TIM_FLAG_UPDATE) != RESET)
    {
        __HAL_TIM_CLEAR_FLAG(&htim2, TIM_FLAG_UPDATE);
        vTaskNotifyGiveFromISR(g_acq_task, &woken);
    }
    portYIELD_FROM_ISR(woken);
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
    htim2.Init.Prescaler         = 7;     /* 1 MHz */
    htim2.Init.CounterMode       = TIM_COUNTERMODE_UP;
    htim2.Init.Period            = 999;   /* 1 kHz */
    htim2.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    HAL_TIM_Base_Init(&htim2);

    HAL_NVIC_SetPriority(TIM2_IRQn, 6, 0);
    HAL_NVIC_EnableIRQ(TIM2_IRQn);
    /* 在命令任务中启动，避免调度器启动前触发通知 */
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

/**
 * demo-15-rtos：FreeRTOS-Kernel V11.3.3，Cortex-M3 GCC port
 *
 * 任务：
 *   t10   10 ms 周期，优先级 3
 *   t100  100 ms 周期，优先级 2
 *   t1s   1 s 周期，优先级 1
 *   stats 1 s 打印 vTaskList / 栈水位 / 堆余量，优先级 5
 *   lat   TIM2 100 Hz ISR -> 队列 -> 任务，测 FromISR 唤醒延迟，优先级 6
 *
 * 第 5~15 秒让 t10 忙等 200 ms，观察 t100/t1s 被饿死；stats 优先级更高，仍可输出。
 * heap_4，configTOTAL_HEAP_SIZE = 12 KB，RAM 预算见 README。
 */
#include "main.h"

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"

#include <stdio.h>

extern void xPortSysTickHandler(void);

static UART_HandleTypeDef huart1;
static TIM_HandleTypeDef htim2;

static QueueHandle_t g_latency_queue;
static TaskHandle_t g_t10_task = NULL;
static TaskHandle_t g_t100_task = NULL;
static TaskHandle_t g_t1s_task = NULL;
static volatile uint32_t g_t10_count = 0;
static volatile uint32_t g_t100_count = 0;
static volatile uint32_t g_t1s_count = 0;
static volatile uint32_t g_hog = 0;

static volatile uint32_t g_lat_min = 0xFFFFFFFFUL;
static volatile uint32_t g_lat_max = 0;
static volatile uint32_t g_lat_sum = 0;
static volatile uint32_t g_lat_count = 0;

static void SystemClock_Config(void);
static void GPIO_Init(void);
static void USART1_Init(void);
static void DWT_Init(void);
static void TIM2_Init(void);

static void Task10ms(void *argument);
static void Task100ms(void *argument);
static void Task1s(void *argument);
static void TaskStats(void *argument);
static void TaskLatency(void *argument);

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    NVIC_SetPriorityGrouping(NVIC_PRIORITYGROUP_4);
    GPIO_Init();
    USART1_Init();
    DWT_Init();
    TIM2_Init();

    printf("\r\n[demo-15] FreeRTOS V11.3.3, 3 periodic tasks + stats + latency\r\n");

    g_latency_queue = xQueueCreate(4, sizeof(uint32_t));
    if (g_latency_queue == NULL)
    {
        Error_Handler();
    }

    xTaskCreate(TaskLatency, "lat", 128, NULL, 6, NULL);
    xTaskCreate(TaskStats, "stats", 384, NULL, 5, NULL);
    xTaskCreate(Task10ms, "t10", 128, NULL, 3, &g_t10_task);
    xTaskCreate(Task100ms, "t100", 128, NULL, 2, &g_t100_task);
    xTaskCreate(Task1s, "t1s", 128, NULL, 1, &g_t1s_task);

    vTaskStartScheduler();

    /* 只有堆不足时才会到达这里 */
    Error_Handler();
    return 0;
}

static void Task10ms(void *argument)
{
    (void)argument;
    TickType_t last = xTaskGetTickCount();
    for (;;)
    {
        g_t10_count++;

        if (g_hog)
        {
            /* 忙等 200 ms，不调用阻塞 API：低优先级任务得不到 CPU */
            TickType_t start = xTaskGetTickCount();
            while ((xTaskGetTickCount() - start) < pdMS_TO_TICKS(200))
            {
                __NOP();
            }
        }

        xTaskDelayUntil(&last, pdMS_TO_TICKS(10));
    }
}

static void Task100ms(void *argument)
{
    (void)argument;
    TickType_t last = xTaskGetTickCount();
    for (;;)
    {
        g_t100_count++;
        xTaskDelayUntil(&last, pdMS_TO_TICKS(100));
    }
}

static void Task1s(void *argument)
{
    (void)argument;
    TickType_t last = xTaskGetTickCount();
    for (;;)
    {
        g_t1s_count++;
        xTaskDelayUntil(&last, pdMS_TO_TICKS(1000));
    }
}

static void TaskStats(void *argument)
{
    (void)argument;
    char task_list[384];
    TickType_t last = xTaskGetTickCount();

    for (;;)
    {
        uint32_t sec = (uint32_t)(xTaskGetTickCount() / configTICK_RATE_HZ);
        g_hog = (sec >= 5U && sec < 15U) ? 1U : 0U;

        uint32_t lat_n = g_lat_count;
        uint32_t lat_avg = (lat_n > 0U) ? (g_lat_sum / lat_n) : 0U;

        printf("[demo-15] t=%lu s t10=%lu t100=%lu t1s=%lu hog=%lu heap=%lu lat(n=%lu min=%lu avg=%lu max=%lu)\r\n",
               (unsigned long)sec,
               (unsigned long)g_t10_count, (unsigned long)g_t100_count,
               (unsigned long)g_t1s_count, (unsigned long)g_hog,
               (unsigned long)xPortGetFreeHeapSize(),
               (unsigned long)lat_n, (unsigned long)g_lat_min,
               (unsigned long)lat_avg, (unsigned long)g_lat_max);

        printf("[demo-15] stack high water (words): t10=%u t100=%u t1s=%u stats=%u\r\n",
               (unsigned)uxTaskGetStackHighWaterMark(g_t10_task),
               (unsigned)uxTaskGetStackHighWaterMark(g_t100_task),
               (unsigned)uxTaskGetStackHighWaterMark(g_t1s_task),
               (unsigned)uxTaskGetStackHighWaterMark(NULL));

        vTaskList(task_list);
        printf("Name          State Prio Stack Num\r\n%s", task_list);

        xTaskDelayUntil(&last, pdMS_TO_TICKS(1000));
    }
}

static void TaskLatency(void *argument)
{
    (void)argument;
    uint32_t token;

    /* 调度器已运行，再启动 TIM2 中断，避免在启动前调用 FromISR API */
    HAL_TIM_Base_Start_IT(&htim2);

    for (;;)
    {
        if (xQueueReceive(g_latency_queue, &token, portMAX_DELAY) == pdTRUE)
        {
            uint32_t latency = DWT->CYCCNT - token;
            g_lat_sum += latency;
            if (latency < g_lat_min)
            {
                g_lat_min = latency;
            }
            if (latency > g_lat_max)
            {
                g_lat_max = latency;
            }
            g_lat_count++;
        }
    }
}

void TIM2_IRQHandler(void)
{
    BaseType_t higher_priority_task_woken = pdFALSE;

    if (__HAL_TIM_GET_FLAG(&htim2, TIM_FLAG_UPDATE) != RESET)
    {
        __HAL_TIM_CLEAR_FLAG(&htim2, TIM_FLAG_UPDATE);
        uint32_t token = DWT->CYCCNT;
        xQueueSendFromISR(g_latency_queue, &token, &higher_priority_task_woken);
        HAL_GPIO_TogglePin(HB_PORT, HB_PIN);
    }

    portYIELD_FROM_ISR(higher_priority_task_woken);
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

static void DWT_Init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

static void TIM2_Init(void)
{
    __HAL_RCC_TIM2_CLK_ENABLE();
    htim2.Instance               = TIM2;
    htim2.Init.Prescaler         = 7;     /* 1 MHz */
    htim2.Init.CounterMode       = TIM_COUNTERMODE_UP;
    htim2.Init.Period            = 9999;  /* 100 Hz */
    htim2.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    HAL_TIM_Base_Init(&htim2);

    /* 调用 FromISR 的中断优先级必须 >= configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY (5) */
    HAL_NVIC_SetPriority(TIM2_IRQn, 6, 0);
    HAL_NVIC_EnableIRQ(TIM2_IRQn);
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

/* FreeRTOS 接管 SysTick；HAL 的 tick 也在同一个 ISR 中递增 */
void SysTick_Handler(void)
{
    HAL_IncTick();
    xPortSysTickHandler();
}

void Error_Handler(void)
{
    __disable_irq();
    while (1) {}
}

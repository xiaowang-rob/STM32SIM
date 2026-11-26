/**
 * demo-17-mutex：互斥量保护共享结构 + WWDG 超时复位
 *
 * writer（优先级 3）在 seq/a/b 三个字段之间 taskYIELD，制造半更新窗口。
 * reader（优先级 2）读取并校验 a == seq && b == ~seq。
 *   默认：互斥量保护，bad 应为 0。
 *   -DNO_MUTEX：去掉互斥量，bad 快速增长，复现数据错乱。
 * wdog（优先级 1，最低）每 150 ms 喂 WWDG。
 *   -DWWDG_FAULT：3 秒后挂起喂狗任务，约 262 ms 后 WWDG 复位；
 *   复位后串口打印 RCC->CSR 的 WWDG 复位源，系统重新初始化并继续运行。
 */
#include "main.h"

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#include <stdio.h>

extern void xPortSysTickHandler(void);

typedef struct
{
    volatile uint32_t seq;
    volatile uint32_t a;
    volatile uint32_t b;
} shared_t;

static UART_HandleTypeDef huart1;
static WWDG_HandleTypeDef hwwdg;
static SemaphoreHandle_t g_mutex;
static shared_t g_shared;
static volatile uint32_t g_reads = 0;
static volatile uint32_t g_bad = 0;

static void SystemClock_Config(void);
static void GPIO_Init(void);
static void USART1_Init(void);
static void WWDG_Init(void);
static void print_reset_source(void);

static void TaskWriter(void *argument);
static void TaskReader(void *argument);
static void TaskStats(void *argument);
static void TaskWatchdog(void *argument);

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    NVIC_SetPriorityGrouping(NVIC_PRIORITYGROUP_4);
    GPIO_Init();
    USART1_Init();
    print_reset_source();

    printf("\r\n[demo-17] mutex + WWDG, mode=%s\r\n",
#ifdef NO_MUTEX
           "NO MUTEX"
#else
           "mutex"
#endif
    );

#ifndef NO_MUTEX
    g_mutex = xSemaphoreCreateMutex();
    if (g_mutex == NULL)
    {
        Error_Handler();
    }
#endif

    g_shared.seq = 0;
    g_shared.a = 0;
    g_shared.b = ~0U;

    WWDG_Init();

    xTaskCreate(TaskStats, "stats", 256, NULL, 4, NULL);
    xTaskCreate(TaskWriter, "writer", 128, NULL, 3, NULL);
    xTaskCreate(TaskReader, "reader", 128, NULL, 2, NULL);
    xTaskCreate(TaskWatchdog, "wdog", 128, NULL, 1, NULL);

    vTaskStartScheduler();
    Error_Handler();
    return 0;
}

static void TaskWriter(void *argument)
{
    (void)argument;
    for (;;)
    {
        if (g_mutex != NULL)
        {
            xSemaphoreTake(g_mutex, portMAX_DELAY);
        }

        g_shared.seq++;
        g_shared.a = g_shared.seq;
        taskYIELD(); /* 制造半更新窗口：reader 可能在这里读到新 seq/旧 b */
        g_shared.b = ~g_shared.seq;

        if (g_mutex != NULL)
        {
            xSemaphoreGive(g_mutex);
        }

        vTaskDelay(pdMS_TO_TICKS(2));
    }
}

static void TaskReader(void *argument)
{
    (void)argument;
    for (;;)
    {
        if (g_mutex != NULL)
        {
            xSemaphoreTake(g_mutex, portMAX_DELAY);
        }

        uint32_t seq = g_shared.seq;
        uint32_t a = g_shared.a;
        uint32_t b = g_shared.b;

        if (g_mutex != NULL)
        {
            xSemaphoreGive(g_mutex);
        }

        if (a != seq || b != ~seq)
        {
            g_bad++;
        }
        g_reads++;

        vTaskDelay(pdMS_TO_TICKS(1));
    }
}

static void TaskStats(void *argument)
{
    (void)argument;
    TickType_t last = xTaskGetTickCount();

    for (;;)
    {
        printf("[demo-17] reads=%lu bad=%lu heap=%lu\r\n",
               (unsigned long)g_reads, (unsigned long)g_bad,
               (unsigned long)xPortGetFreeHeapSize());
        xTaskDelayUntil(&last, pdMS_TO_TICKS(1000));
    }
}

static void TaskWatchdog(void *argument)
{
    (void)argument;
    TickType_t last = xTaskGetTickCount();

    for (;;)
    {
#ifdef WWDG_FAULT
        if (xTaskGetTickCount() > pdMS_TO_TICKS(3000))
        {
            printf("[demo-17] stop feeding WWDG, expect reset\r\n");
            vTaskSuspend(NULL);
        }
#endif
        HAL_WWDG_Refresh(&hwwdg);
        xTaskDelayUntil(&last, pdMS_TO_TICKS(WDG_FEED_PERIOD_MS));
    }
}

static void WWDG_Init(void)
{
    __HAL_RCC_WWDG_CLK_ENABLE();

    hwwdg.Instance         = WWDG;
    hwwdg.Init.Prescaler   = WWDG_PRESCALER_VAL;
    hwwdg.Init.Window      = WWDG_WINDOW_VAL;
    hwwdg.Init.Counter     = WWDG_COUNTER_VAL;
    hwwdg.Init.EWIMode     = WWDG_EWI_DISABLE;
    if (HAL_WWDG_Init(&hwwdg) != HAL_OK)
    {
        Error_Handler();
    }
}

static void print_reset_source(void)
{
    if (__HAL_RCC_GET_FLAG(RCC_FLAG_WWDGRST))
    {
        printf("[demo-17] reset source: WWDG\r\n");
    }
    else if (__HAL_RCC_GET_FLAG(RCC_FLAG_IWDGRST))
    {
        printf("[demo-17] reset source: IWDG\r\n");
    }
    else if (__HAL_RCC_GET_FLAG(RCC_FLAG_SFTRST))
    {
        printf("[demo-17] reset source: software\r\n");
    }
    else if (__HAL_RCC_GET_FLAG(RCC_FLAG_PORRST))
    {
        printf("[demo-17] reset source: power-on\r\n");
    }
    else if (__HAL_RCC_GET_FLAG(RCC_FLAG_PINRST))
    {
        printf("[demo-17] reset source: NRST pin\r\n");
    }
    else
    {
        printf("[demo-17] reset source: unknown\r\n");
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

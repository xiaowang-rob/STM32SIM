/**
 * demo-26b-motor：步进电机梯形加减速 + 位置反馈（FreeRTOS）
 *
 * 串口命令（USART1，115200）：
 *   move 400   移动到绝对位置 400 步（可负）
 *   stop       立即停止
 *   help
 *
 * TIM3 10 kHz 更新中断是步进节拍源：
 *   g_acc += g_speed；每累计 10000 发一个整步，并更新 g_position。
 *   位置到达 g_target 后自动停。
 * 运动任务每 10 ms 按梯形曲线更新 g_speed：
 *   剩余步数 > 制动距离 -> 加速；否则减速。
 * 命令任务：UART ISR -> 字符队列 -> 行解析 -> 目标队列。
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
static TIM_HandleTypeDef htim3;

static QueueHandle_t g_cmd_queue;
static QueueHandle_t g_move_queue;

static volatile uint8_t g_rx_byte;
static volatile uint32_t g_speed = 0;
static volatile uint32_t g_acc = 0;
static volatile int32_t g_position = 0;
static volatile int32_t g_target = 0;
static volatile int8_t g_dir = 1;
static volatile uint8_t g_moving = 0;
static volatile uint8_t g_phase = 0;
static volatile uint32_t g_uart_rx_count = 0;
static volatile uint32_t g_cmd_count = 0;

static void SystemClock_Config(void);
static void GPIO_Init(void);
static void USART1_Init(void);
static void TIM3_Init(void);
static void step_output(uint8_t phase);
static void TaskMotion(void *argument);
static void TaskCmd(void *argument);
static void TaskMonitor(void *argument);
static void process_line(char *line);

int main(void)
{
    /* Wokwi 不保证 0x00000000 的 Flash 别名可用；显式设置向量表基址，
     * FreeRTOS 的 prvPortStartFirstTask / SVC 才能取到正确向量。 */
    SCB->VTOR = FLASH_BASE;

    HAL_Init();
    SystemClock_Config();
    NVIC_SetPriorityGrouping(NVIC_PRIORITYGROUP_4);
    GPIO_Init();
    USART1_Init();
    TIM3_Init();

    printf("\r\n[demo-26b] stepper trapezoid, commands: move N | stop | help\r\n");

    g_cmd_queue = xQueueCreate(64, sizeof(uint8_t));
    g_move_queue = xQueueCreate(4, sizeof(int32_t));
    if (g_cmd_queue == NULL || g_move_queue == NULL)
    {
        Error_Handler();
    }

    xTaskCreate(TaskMotion, "motion", 192, NULL, 3, NULL);
    xTaskCreate(TaskCmd, "cmd", 320, NULL, 2, NULL);
    xTaskCreate(TaskMonitor, "mon", 192, NULL, 1, NULL);

    vTaskStartScheduler();
    Error_Handler();
    return 0;
}

static void TaskMotion(void *argument)
{
    (void)argument;
    HAL_TIM_Base_Start_IT(&htim3);

    for (;;)
    {
        int32_t target;
        while (xQueueReceive(g_move_queue, &target, 0) == pdTRUE)
        {
            taskENTER_CRITICAL();
            g_target = target;
            g_dir = (target >= g_position) ? 1 : -1;
            g_moving = (target != g_position) ? 1U : 0U;
            g_speed = 0;
            g_acc = 0;
            taskEXIT_CRITICAL();
            printf("[demo-26b] move target=%ld from=%ld\r\n",
                   (long)target, (long)g_position);
        }

        if (g_moving)
        {
            int32_t remaining = (g_target > g_position) ? (g_target - g_position)
                                                        : (g_position - g_target);
            uint32_t speed = g_speed;
            uint32_t stop_dist = (speed * speed) / (2U * ACCEL);

            if ((uint32_t)remaining <= stop_dist)
            {
                speed = (speed > ACCEL_STEP) ? (speed - ACCEL_STEP) : 0U;
            }
            else
            {
                speed += ACCEL_STEP;
                if (speed > MAX_SPEED)
                {
                    speed = MAX_SPEED;
                }
            }

            if (speed == 0U && remaining > 0)
            {
                speed = ACCEL_STEP; /* 防止参数误差导致卡住 */
            }

            g_speed = speed;
        }
        else
        {
            g_speed = 0;
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

static void TaskCmd(void *argument)
{
    (void)argument;
    char line[32];
    uint32_t len = 0;
    uint8_t byte;

    HAL_UART_Receive_IT(&huart1, (uint8_t *)&g_rx_byte, 1);
    printf("[demo-26b] cmd ready\r\n");

    for (;;)
    {
        if (xQueueReceive(g_cmd_queue, &byte, portMAX_DELAY) != pdTRUE)
        {
            continue;
        }

        g_cmd_count++;
        /* 回显输入字符：Wokwi Terminal 本身不回显，便于确认链路 */
        HAL_UART_Transmit(&huart1, &byte, 1, 10);

        if (byte == '\r' || byte == '\n')
        {
            if (len > 0U)
            {
                line[len] = '\0';
                process_line(line);
                len = 0;
            }
        }
        else if (len < sizeof(line) - 1U)
        {
            line[len++] = (char)byte;
        }
    }
}

static void process_line(char *line)
{
    if (strncmp(line, "move", 4) == 0)
    {
        char *end = NULL;
        long value = strtol(line + 4, &end, 10);
        if (end != line + 4)
        {
            int32_t target = (int32_t)value;
            if (xQueueSend(g_move_queue, &target, 0) != pdTRUE)
            {
                printf("[demo-26b] command queue full\r\n");
            }
        }
        else
        {
            printf("[demo-26b] usage: move 400\r\n");
        }
    }
    else if (strcmp(line, "stop") == 0)
    {
        int32_t target = g_position;
        xQueueSend(g_move_queue, &target, 0);
        printf("[demo-26b] stop at %ld\r\n", (long)g_position);
    }
    else if (strcmp(line, "help") == 0)
    {
        printf("[demo-26b] commands: move N | stop | help\r\n");
    }
    else
    {
        printf("[demo-26b] unknown: %s\r\n", line);
    }
}

static void TaskMonitor(void *argument)
{
    (void)argument;
    TickType_t last = xTaskGetTickCount();

    for (;;)
    {
        printf("[demo-26b] pos=%ld target=%ld speed=%lu moving=%u rx=%lu cmd=%lu\r\n",
               (long)g_position, (long)g_target, (unsigned long)g_speed,
               (unsigned)g_moving, (unsigned long)g_uart_rx_count,
               (unsigned long)g_cmd_count);
        xTaskDelayUntil(&last, pdMS_TO_TICKS(1000));
    }
}

static void step_output(uint8_t phase)
{
    static const uint8_t table[4][4] = {
        {1, 0, 1, 0}, /* A+ B+ */
        {0, 1, 1, 0}, /* A- B+ */
        {0, 1, 0, 1}, /* A- B- */
        {1, 0, 0, 1}  /* A+ B- */
    };
    const uint8_t *p = table[phase & 3U];
    HAL_GPIO_WritePin(MOTOR_PORT, GPIO_PIN_4, p[0] ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(MOTOR_PORT, GPIO_PIN_5, p[1] ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(MOTOR_PORT, GPIO_PIN_6, p[2] ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(MOTOR_PORT, GPIO_PIN_7, p[3] ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void TIM3_IRQHandler(void)
{
    if (__HAL_TIM_GET_FLAG(&htim3, TIM_FLAG_UPDATE) != RESET)
    {
        __HAL_TIM_CLEAR_FLAG(&htim3, TIM_FLAG_UPDATE);

        if (!g_moving)
        {
            return;
        }

        g_acc += g_speed;
        if (g_acc >= STEP_TICK_HZ)
        {
            g_acc -= STEP_TICK_HZ;
            g_phase = (uint8_t)((g_phase + 1U) & 3U);
            step_output(g_phase);
            g_position += g_dir;

            if ((g_dir > 0 && g_position >= g_target) ||
                (g_dir < 0 && g_position <= g_target))
            {
                g_moving = 0;
                g_speed = 0;
            }
        }
    }
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART1)
    {
        BaseType_t woken = pdFALSE;
        g_uart_rx_count++;
        xQueueSendFromISR(g_cmd_queue, (const void *)&g_rx_byte, &woken);
        HAL_UART_Receive_IT(&huart1, (uint8_t *)&g_rx_byte, 1);
        portYIELD_FROM_ISR(woken);
    }
}

void USART1_IRQHandler(void)
{
    HAL_UART_IRQHandler(&huart1);
}

static void TIM3_Init(void)
{
    __HAL_RCC_TIM3_CLK_ENABLE();
    htim3.Instance               = TIM3;
    htim3.Init.Prescaler         = 7;    /* 1 MHz */
    htim3.Init.CounterMode       = TIM_COUNTERMODE_UP;
    htim3.Init.Period            = 499;  /* 2 kHz: 2000 ticks/s */
    htim3.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    HAL_TIM_Base_Init(&htim3);

    HAL_NVIC_SetPriority(TIM3_IRQn, 6, 0);
    HAL_NVIC_EnableIRQ(TIM3_IRQn);
}

static void GPIO_Init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    LED_GPIO_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};
    gpio.Pin   = MOTOR_PINS;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(MOTOR_PORT, &gpio);
    HAL_GPIO_WritePin(MOTOR_PORT, MOTOR_PINS, GPIO_PIN_RESET);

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

/**
 * demo-16-queue：USART1 中断收帧 -> 队列 -> 任务
 *
 * USART1（PA9/PA10）在 diagram 中短接成回环：
 *   tx 任务每 10 ms 发送一帧（100 帧/秒，共 6000 帧）。
 *   USART1 RX 中断逐字节 xQueueSendFromISR 到 256 字节队列。
 *   rx 任务 xQueueReceive，状态机解析 0xAA55 帧，校验 CRC16-Modbus。
 * USART2（PA2 TX）作为调试口，统计每秒打印一次。
 *
 * 期望：frames=6000 lost=0 crc_err=0 overflow=0。
 * 真实场景把 PA9/PA10 回环换成 PC 串口，PC 以 100 帧/秒发送即可。
 */
#include "main.h"

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"

#include <stdio.h>

extern void xPortSysTickHandler(void);

static UART_HandleTypeDef huart1;
static UART_HandleTypeDef huart2;
static QueueHandle_t g_byte_queue;

static volatile uint8_t g_rx_byte;
static volatile uint32_t g_tx_frames = 0;
static volatile uint32_t g_rx_frames = 0;
static volatile uint32_t g_crc_err = 0;
static volatile uint32_t g_frame_err = 0;
static volatile uint32_t g_lost = 0;
static volatile uint32_t g_overflow = 0;
static volatile uint8_t g_tx_done = 0;

typedef enum
{
    S_AA = 0,
    S_55,
    S_LEN,
    S_CMD,
    S_PAYLOAD,
    S_CRC0,
    S_CRC1
} parse_state_t;

static parse_state_t g_state = S_AA;
static uint8_t g_len = 0;
static uint8_t g_cmd = 0;
static uint8_t g_payload[8];
static uint8_t g_payload_idx = 0;
static uint16_t g_crc_rx = 0;
static uint32_t g_expected_seq = 0;
static uint8_t g_seq_valid = 0;

static void SystemClock_Config(void);
static void GPIO_Init(void);
static void USART1_Init(void);
static void USART2_Init(void);
static void USART1_NVIC_Init(void);

static void TaskTx(void *argument);
static void TaskRx(void *argument);
static void TaskStats(void *argument);

static uint16_t crc16_modbus(const uint8_t *data, uint16_t len);
static void send_frame(uint32_t seq);
static void parse_byte(uint8_t byte);
static void handle_frame(void);

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    NVIC_SetPriorityGrouping(NVIC_PRIORITYGROUP_4);
    GPIO_Init();
    USART1_Init();
    USART2_Init();
    USART1_NVIC_Init();

    printf("\r\n[demo-16] UART ISR -> queue -> task, 100 frames/s\r\n");

    g_byte_queue = xQueueCreate(256, sizeof(uint8_t));
    if (g_byte_queue == NULL)
    {
        Error_Handler();
    }

    xTaskCreate(TaskRx, "rx", 192, NULL, 3, NULL);
    xTaskCreate(TaskTx, "tx", 192, NULL, 2, NULL);
    xTaskCreate(TaskStats, "stats", 256, NULL, 1, NULL);

    vTaskStartScheduler();
    Error_Handler();
    return 0;
}

static void TaskTx(void *argument)
{
    (void)argument;

    /* 调度器已运行，再开启接收中断 */
    HAL_UART_Receive_IT(&huart1, (uint8_t *)&g_rx_byte, 1);

    TickType_t last = xTaskGetTickCount();
    for (uint32_t seq = 0; seq < TX_FRAMES; seq++)
    {
        send_frame(seq);
        g_tx_frames++;
        xTaskDelayUntil(&last, pdMS_TO_TICKS(10));
    }

    g_tx_done = 1;
    vTaskSuspend(NULL);
}

static void TaskRx(void *argument)
{
    (void)argument;
    uint8_t byte;

    for (;;)
    {
        if (xQueueReceive(g_byte_queue, &byte, portMAX_DELAY) == pdTRUE)
        {
            parse_byte(byte);
        }
    }
}

static void TaskStats(void *argument)
{
    (void)argument;
    TickType_t last = xTaskGetTickCount();

    for (;;)
    {
        printf("[demo-16] t=%lu s tx=%lu rx=%lu lost=%lu crc_err=%lu frame_err=%lu overflow=%lu\r\n",
               (unsigned long)(xTaskGetTickCount() / configTICK_RATE_HZ),
               (unsigned long)g_tx_frames, (unsigned long)g_rx_frames,
               (unsigned long)g_lost, (unsigned long)g_crc_err,
               (unsigned long)g_frame_err, (unsigned long)g_overflow);

        if (g_tx_done)
        {
            printf("[demo-16] DONE frames=%lu lost=%lu crc_err=%lu frame_err=%lu overflow=%lu\r\n",
                   (unsigned long)g_rx_frames, (unsigned long)g_lost,
                   (unsigned long)g_crc_err, (unsigned long)g_frame_err,
                   (unsigned long)g_overflow);
            vTaskSuspend(NULL);
        }

        xTaskDelayUntil(&last, pdMS_TO_TICKS(1000));
    }
}

/* ---------------- 协议 ---------------- */

static uint16_t crc16_modbus(const uint8_t *data, uint16_t len)
{
    uint16_t crc = 0xFFFF;
    for (uint16_t i = 0; i < len; i++)
    {
        crc ^= data[i];
        for (uint8_t b = 0; b < 8; b++)
        {
            if (crc & 1U)
            {
                crc = (uint16_t)((crc >> 1) ^ 0xA001U);
            }
            else
            {
                crc >>= 1;
            }
        }
    }
    return crc;
}

static void send_frame(uint32_t seq)
{
    uint8_t frame[FRAME_TOTAL_LEN];
    frame[0] = 0xAA;
    frame[1] = 0x55;
    frame[2] = FRAME_PAYLOAD_LEN;
    frame[3] = 0x01; /* cmd: data */
    frame[4] = (uint8_t)(seq);
    frame[5] = (uint8_t)(seq >> 8);
    frame[6] = (uint8_t)(seq >> 16);
    frame[7] = (uint8_t)(seq >> 24);

    uint16_t crc = crc16_modbus(&frame[2], 2U + FRAME_PAYLOAD_LEN);
    frame[8] = (uint8_t)(crc & 0xFFU);
    frame[9] = (uint8_t)(crc >> 8);

    HAL_UART_Transmit(&huart1, frame, FRAME_TOTAL_LEN, 10);
}

/* 字节流状态机：处理半包、粘包 */
static void parse_byte(uint8_t byte)
{
    switch (g_state)
    {
    case S_AA:
        if (byte == 0xAA)
        {
            g_state = S_55;
        }
        break;

    case S_55:
        if (byte == 0x55)
        {
            g_state = S_LEN;
        }
        else if (byte != 0xAA)
        {
            g_state = S_AA;
        }
        break;

    case S_LEN:
        if (byte >= 1U && byte <= 8U)
        {
            g_len = byte;
            g_payload_idx = 0;
            g_state = S_CMD;
        }
        else
        {
            g_frame_err++;
            g_state = S_AA;
        }
        break;

    case S_CMD:
        g_cmd = byte;
        g_state = S_PAYLOAD;
        break;

    case S_PAYLOAD:
        g_payload[g_payload_idx++] = byte;
        if (g_payload_idx >= g_len)
        {
            g_state = S_CRC0;
        }
        break;

    case S_CRC0:
        g_crc_rx = byte;
        g_state = S_CRC1;
        break;

    case S_CRC1:
        g_crc_rx |= (uint16_t)((uint16_t)byte << 8);
        handle_frame();
        g_state = S_AA;
        break;

    default:
        g_state = S_AA;
        break;
    }
}

static void handle_frame(void)
{
    uint8_t buf[10];
    buf[0] = g_len;
    buf[1] = g_cmd;
    for (uint8_t i = 0; i < g_len; i++)
    {
        buf[2 + i] = g_payload[i];
    }

    uint16_t crc = crc16_modbus(buf, (uint16_t)(2U + g_len));
    if (crc != g_crc_rx)
    {
        g_crc_err++;
        return;
    }

    if (g_len != FRAME_PAYLOAD_LEN || g_cmd != 0x01)
    {
        g_frame_err++;
        return;
    }

    uint32_t seq = (uint32_t)g_payload[0] | ((uint32_t)g_payload[1] << 8) |
                   ((uint32_t)g_payload[2] << 16) | ((uint32_t)g_payload[3] << 24);

    if (!g_seq_valid)
    {
        g_seq_valid = 1;
        g_expected_seq = seq;
    }

    if (seq != g_expected_seq)
    {
        g_lost += (seq - g_expected_seq);
    }
    g_expected_seq = seq + 1U;
    g_rx_frames++;
}

/* ---------------- 串口 ---------------- */

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART1)
    {
        BaseType_t woken = pdFALSE;
        if (xQueueSendFromISR(g_byte_queue, (const void *)&g_rx_byte, &woken) != pdTRUE)
        {
            g_overflow++;
        }
        HAL_UART_Receive_IT(&huart1, (uint8_t *)&g_rx_byte, 1);
        portYIELD_FROM_ISR(woken);
    }
}

void USART1_IRQHandler(void)
{
    HAL_UART_IRQHandler(&huart1);
}

static void USART1_NVIC_Init(void)
{
    /* 调用 FromISR API 的中断优先级必须 >= 5 */
    HAL_NVIC_SetPriority(USART1_IRQn, 6, 0);
    HAL_NVIC_EnableIRQ(USART1_IRQn);
}

static void USART1_Init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_USART1_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};
    gpio.Pin   = LOOP_TX_PIN;
    gpio.Mode  = GPIO_MODE_AF_PP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOA, &gpio);

    gpio.Pin  = LOOP_RX_PIN;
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

static void USART2_Init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_USART2_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};
    gpio.Pin   = DBG_TX_PIN;
    gpio.Mode  = GPIO_MODE_AF_PP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOA, &gpio);

    huart2.Instance          = USART2;
    huart2.Init.BaudRate     = 115200;
    huart2.Init.WordLength   = UART_WORDLENGTH_8B;
    huart2.Init.StopBits     = UART_STOPBITS_1;
    huart2.Init.Parity       = UART_PARITY_NONE;
    huart2.Init.Mode         = UART_MODE_TX;
    huart2.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
    huart2.Init.OverSampling = UART_OVERSAMPLING_16;
    if (HAL_UART_Init(&huart2) != HAL_OK)
    {
        Error_Handler();
    }
}

int _write(int file, char *ptr, int len)
{
    (void)file;
    HAL_UART_Transmit(&huart2, (uint8_t *)ptr, (uint16_t)len, HAL_MAX_DELAY);
    return len;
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

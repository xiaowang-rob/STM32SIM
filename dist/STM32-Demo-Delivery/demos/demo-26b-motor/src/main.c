/**
 * demo-26b-motor（Wokwi 裸机可运行版）
 *
 * Wokwi 的 STM32F103 Blue Pill 对 FreeRTOS 的 SVC/PSP 启动支持不完整，
 * FreeRTOS 版本会停在 prvTaskExitError。本文件用裸机协作调度实现同样的功能；
 * FreeRTOS 参考代码见 freertos-reference/。
 *
 * 串口命令（USART1，115200，Wokwi Terminal，回车结束）：
 *   move 400   移动到绝对位置 400 步（可负）
 *   move -200
 *   stop
 *   help
 *
 * 运动：
 *   TIM3 2 kHz 计数由主循环轮询 UIF 作为步进节拍；
 *   主循环每 10 ms 按梯形曲线更新速度（ACCEL / MAX_SPEED）。
 *   主循环轮询 USART1 RXNE，把字符放入 64 字节环形缓冲并回显/解析。
 */
#include "main.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static UART_HandleTypeDef huart1;
static TIM_HandleTypeDef htim3;

static volatile uint32_t g_speed = 0;
static volatile uint32_t g_acc = 0;
static volatile int32_t g_position = 0;
static volatile int32_t g_target = 0;
static volatile int8_t g_dir = 1;
static volatile uint8_t g_moving = 0;
static volatile uint8_t g_phase = 0;

static volatile uint8_t g_rx_byte;
static volatile uint32_t g_uart_rx_count = 0;
static volatile uint32_t g_cmd_count = 0;

#define RX_RING_SIZE 64U
static volatile uint8_t g_rx_ring[RX_RING_SIZE];
static volatile uint32_t g_rx_head = 0;
static volatile uint32_t g_rx_tail = 0;

static void SystemClock_Config(void);
static void GPIO_Init(void);
static void USART1_Init(void);
static void TIM3_Init(void);
static void step_output(uint8_t phase);
static void motion_update(void);
static void uart_poll(void);
static void step_poll(void);
static void process_line(char *line);

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    GPIO_Init();
    USART1_Init();
    TIM3_Init();

    printf("\r\n[demo-26b] bare-metal stepper, commands: move N | stop | help\r\n");
    printf("[demo-26b] cmd ready\r\n");

    HAL_TIM_Base_Start(&htim3);

    char line[32];
    uint32_t line_len = 0;
    uint32_t last_motion = HAL_GetTick();
    uint32_t last_print = last_motion;
    uint32_t last_btn = last_motion;
    uint8_t btn_raw_prev = 1;
    uint8_t btn_stable = 1;
    uint8_t btn_cnt = 0;
    uint8_t btn_mode = 0;

    while (1)
    {
        /* Wokwi Blue Pill 的 NVIC 中断投递不可靠，串口改为轮询 RXNE */
        uart_poll();
        step_poll();

        /* 串口命令：主循环回显与解析 */
        while (g_rx_tail != g_rx_head)
        {
            uint8_t byte = g_rx_ring[g_rx_tail];
            g_rx_tail = (g_rx_tail + 1U) % RX_RING_SIZE;

            HAL_UART_Transmit(&huart1, &byte, 1, 10);

            if (byte == '\r' || byte == '\n')
            {
                if (line_len > 0U)
                {
                    line[line_len] = '\0';
                    process_line(line);
                    line_len = 0;
                }
            }
            else if (line_len < sizeof(line) - 1U)
            {
                line[line_len++] = (char)byte;
            }
        }

        uint32_t now = HAL_GetTick();

        /* PA1 按键兜底：部分 Wokwi 扩展版本的串口输入通道不工作 */
        if ((uint32_t)(now - last_btn) >= 20U)
        {
            last_btn = now;
            uint8_t raw = (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_1) == GPIO_PIN_SET) ? 1U : 0U;
            if (raw != btn_raw_prev)
            {
                btn_raw_prev = raw;
                btn_cnt = 0;
            }
            else if (btn_cnt < 2U)
            {
                btn_cnt++;
            }

            if (btn_cnt >= 2U && raw != btn_stable)
            {
                btn_stable = raw;
                if (btn_stable == 0U)
                {
                    if (btn_mode == 0U)
                    {
                        process_line("move 400");
                    }
                    else if (btn_mode == 1U)
                    {
                        process_line("move -200");
                    }
                    else
                    {
                        process_line("stop");
                    }
                    btn_mode = (uint8_t)((btn_mode + 1U) % 3U);
                }
            }
        }

        if ((uint32_t)(now - last_motion) >= 10U)
        {
            last_motion = now;
            motion_update();
        }

        if ((uint32_t)(now - last_print) >= 1000U)
        {
            last_print = now;
            printf("[demo-26b] pos=%ld target=%ld speed=%lu moving=%u rx=%lu cmd=%lu\r\n",
                   (long)g_position, (long)g_target, (unsigned long)g_speed,
                   (unsigned)g_moving, (unsigned long)g_uart_rx_count,
                   (unsigned long)g_cmd_count);
        }
    }
}

static void motion_update(void)
{
    if (!g_moving)
    {
        g_speed = 0;
        return;
    }

    int32_t position = g_position;
    int32_t target = g_target;
    int32_t remaining = (target > position) ? (target - position) : (position - target);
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
        speed = ACCEL_STEP;
    }

    g_speed = speed;
}

static void process_line(char *line)
{
    g_cmd_count++;

    if (strncmp(line, "move", 4) == 0)
    {
        char *end = NULL;
        long value = strtol(line + 4, &end, 10);
        if (end != line + 4)
        {
            int32_t target = (int32_t)value;
            __disable_irq();
            g_target = target;
            g_dir = (target >= g_position) ? 1 : -1;
            g_moving = (target != g_position) ? 1U : 0U;
            g_speed = 0;
            g_acc = 0;
            __enable_irq();
            printf("[demo-26b] move target=%ld from=%ld\r\n",
                   (long)target, (long)g_position);
        }
        else
        {
            printf("[demo-26b] usage: move 400\r\n");
        }
    }
    else if (strcmp(line, "stop") == 0)
    {
        __disable_irq();
        g_target = g_position;
        g_moving = 0;
        g_speed = 0;
        __enable_irq();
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

static void step_poll(void)
{
    while (TIM3->SR & TIM_SR_UIF)
    {
        TIM3->SR = (uint16_t)~TIM_SR_UIF;

        if (!g_moving)
        {
            continue;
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

static void uart_poll(void)
{
    while (USART1->SR & USART_SR_RXNE)
    {
        uint8_t byte = (uint8_t)USART1->DR;
        g_uart_rx_count++;
        uint32_t next = (g_rx_head + 1U) % RX_RING_SIZE;
        if (next != g_rx_tail)
        {
            g_rx_ring[g_rx_head] = byte;
            g_rx_head = next;
        }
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
    htim3.Init.Period            = 499;  /* 2 kHz */
    htim3.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    HAL_TIM_Base_Init(&htim3);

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

    /* PA1 按键：内部上拉，按下为低 */
    gpio.Pin  = GPIO_PIN_1;
    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(GPIOA, &gpio);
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

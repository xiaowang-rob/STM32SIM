/**
 * demo-18-protocol：0xAA55 帧 + CRC16-Modbus，50 Hz 上报
 *
 * 帧：0xAA 0x55 | len(1) | cmd(1) | payload(len) | CRC16(2, little-endian)
 * CRC 覆盖 len/cmd/payload。payload[0..3] = 32 位序号。
 *
 * 为了验证 CRC，每 20 帧故意翻转 CRC 的最低位注入 1 位错误。
 * PC 端用 tools/parse_frames.py 以字节流状态机解析 serial.log，
 * 统计总帧数、CRC 错误、丢帧与序号范围。
 */
#include "main.h"

#include <stdio.h>

static TIM_HandleTypeDef htim2;
static UART_HandleTypeDef huart1;
static volatile uint8_t g_tx_flag = 0;
static uint32_t g_seq = 0;

static void SystemClock_Config(void);
static void GPIO_Init(void);
static void USART1_Init(void);
static void TIM2_Init(void);
static uint16_t crc16_modbus(const uint8_t *data, uint16_t len);
static void send_frame(uint32_t seq);

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    GPIO_Init();
    USART1_Init();

    printf("\r\n[demo-18] AA55 + CRC16-Modbus, 50 Hz, corrupt every %u frames\r\n",
           (unsigned)CORRUPT_EVERY_N);

    uint32_t last_tx = HAL_GetTick();
    while (1)
    {
        uint32_t now = HAL_GetTick();
        if ((uint32_t)(now - last_tx) >= 20U)
        {
            last_tx += 20U;
            send_frame(g_seq);
            g_seq++;
        }
    }
}

static void send_frame(uint32_t seq)
{
    uint8_t frame[FRAME_TOTAL_LEN];
    frame[0] = 0xAA;
    frame[1] = 0x55;
    frame[2] = FRAME_PAYLOAD_LEN;
    frame[3] = 0x10; /* cmd: telemetry */
    frame[4] = (uint8_t)(seq);
    frame[5] = (uint8_t)(seq >> 8);
    frame[6] = (uint8_t)(seq >> 16);
    frame[7] = (uint8_t)(seq >> 24);

    uint16_t crc = crc16_modbus(&frame[2], 2U + FRAME_PAYLOAD_LEN);

    /* 注入 1 位错误：翻转 CRC 最低位 */
    if (CORRUPT_EVERY_N > 0U && (seq % CORRUPT_EVERY_N) == 0U)
    {
        crc ^= 0x0001U;
    }

    frame[8] = (uint8_t)(crc & 0xFFU);
    frame[9] = (uint8_t)(crc >> 8);
    HAL_UART_Transmit(&huart1, frame, FRAME_TOTAL_LEN, 10);
}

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

static void TIM2_Init(void)
{
    __HAL_RCC_TIM2_CLK_ENABLE();
    htim2.Instance               = TIM2;
    htim2.Init.Prescaler         = 7;      /* 1 MHz */
    htim2.Init.CounterMode       = TIM_COUNTERMODE_UP;
    htim2.Init.Period            = 19999;  /* 50 Hz */
    htim2.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    HAL_TIM_Base_Init(&htim2);

    HAL_NVIC_SetPriority(TIM2_IRQn, 2, 0);
    HAL_NVIC_EnableIRQ(TIM2_IRQn);
    HAL_TIM_Base_Start_IT(&htim2);
}

void TIM2_IRQHandler(void)
{
    if (__HAL_TIM_GET_FLAG(&htim2, TIM_FLAG_UPDATE) != RESET)
    {
        __HAL_TIM_CLEAR_FLAG(&htim2, TIM_FLAG_UPDATE);
        g_tx_flag = 1;
    }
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
}

void Error_Handler(void)
{
    __disable_irq();
    while (1) {}
}

#include "bsp_uart.h"

#include "stm32f1xx_hal.h"

static UART_HandleTypeDef s_uart;

void bsp_uart_init(void)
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

    s_uart.Instance          = USART1;
    s_uart.Init.BaudRate     = 115200;
    s_uart.Init.WordLength   = UART_WORDLENGTH_8B;
    s_uart.Init.StopBits     = UART_STOPBITS_1;
    s_uart.Init.Parity       = UART_PARITY_NONE;
    s_uart.Init.Mode         = UART_MODE_TX_RX;
    s_uart.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
    s_uart.Init.OverSampling = UART_OVERSAMPLING_16;
    if (HAL_UART_Init(&s_uart) != HAL_OK)
    {
        for (;;) {}
    }
}

void bsp_uart_write(const uint8_t *data, uint16_t len)
{
    HAL_UART_Transmit(&s_uart, (uint8_t *)data, len, HAL_MAX_DELAY);
}

/* newlib printf 重定向 */
int _write(int file, char *ptr, int len)
{
    (void)file;
    bsp_uart_write((const uint8_t *)ptr, (uint16_t)len);
    return len;
}

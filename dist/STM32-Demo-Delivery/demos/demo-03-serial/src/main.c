/**
 * demo-03-serial：USART1 + printf 重定向
 *
 * 接线：PA9  -> 串口监视器 RX
 *       PA10 <- 串口监视器 TX
 *       GND  -> GND
 */
#include "main.h"

#include <stdio.h>

static UART_HandleTypeDef huart1;

static void SystemClock_Config(void);
static void GPIO_Init(void);
static void USART1_Init(void);

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    GPIO_Init();
    USART1_Init();

    printf("\r\n[demo-03] USART1 ready @ 115200 8N1\r\n");
    printf("[demo-03] SystemCoreClock = %lu Hz\r\n", (unsigned long)SystemCoreClock);

    uint32_t n = 0;
    while (1)
    {
        printf("[demo-03] Hello, 20230001  n=%lu  tick=%lu ms\r\n",
               (unsigned long)n++, (unsigned long)HAL_GetTick());
        HAL_Delay(1000);
    }
}

static void GPIO_Init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};
    /* PA9: USART1_TX, 复用推挽输出 */
    gpio.Pin   = GPIO_PIN_9;
    gpio.Mode  = GPIO_MODE_AF_PP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOA, &gpio);

    /* PA10: USART1_RX, 浮空输入 */
    gpio.Pin  = GPIO_PIN_10;
    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &gpio);
}

static void USART1_Init(void)
{
    __HAL_RCC_USART1_CLK_ENABLE();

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

/* newlib 的 printf 最终调用 _write；重定向到 USART1 */
int _write(int file, char *ptr, int len)
{
    (void)file;
    HAL_UART_Transmit(&huart1, (uint8_t *)ptr, (uint16_t)len, HAL_MAX_DELAY);
    return len;
}

/* 使用内部 8MHz HSI 作为系统时钟 */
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

/**
 * demo-21-clock：HSI 8 MHz -> PLL 72 MHz，用 DWT 验证倍频
 *
 * 优先 HSE 8 MHz × 9 = 72 MHz；若 HSE 未起振，回退 HSI/2 × 16 = 64 MHz。
 * 切换前先在 8 MHz 下测同一段循环的 DWT 周期数，切换后再测一次。
 * 周期数应接近（同一段指令），但换算时间应约为 1/9（72 MHz）。
 *
 * APB1 分频 2（36 MHz），APB2 不分频（72 MHz），Flash 2 等待周期。
 */
#include "main.h"

#include <stdio.h>

static UART_HandleTypeDef huart1;

static void SystemClock_Config_HSI8(void);
static void Clock_To72(void);
static void USART1_Init(void);
static void GPIO_Init(void);
static void DWT_Init(void);
static uint32_t measure_loop(void);
static uint32_t cycles_to_us(uint32_t cycles);
static uint32_t rcc_pll_mul(void);

int main(void)
{
    HAL_Init();
    SystemClock_Config_HSI8();
    GPIO_Init();
    USART1_Init();
    DWT_Init();

    printf("\r\n[demo-21] clock tree: HSI 8 MHz -> PLL\r\n");
    printf("[demo-21] before: SystemCoreClock=%lu Hz RCC->CFGR=0x%08lX\r\n",
           (unsigned long)SystemCoreClock, (unsigned long)RCC->CFGR);

    uint32_t c8 = measure_loop();
    printf("[demo-21] 8 MHz : cycles=%lu time=%lu us\r\n",
           (unsigned long)c8, (unsigned long)cycles_to_us(c8));

    Clock_To72();
    USART1_Init(); /* 重新计算 BRR */

    printf("[demo-21] after : SystemCoreClock=%lu Hz RCC->CFGR=0x%08lX PLLMUL=%lu\r\n",
           (unsigned long)SystemCoreClock, (unsigned long)RCC->CFGR,
           (unsigned long)rcc_pll_mul());

    uint32_t c72 = measure_loop();
    printf("[demo-21] 72 MHz : cycles=%lu time=%lu us\r\n",
           (unsigned long)c72, (unsigned long)cycles_to_us(c72));

    if (c8 > 0U)
    {
        printf("[demo-21] time ratio (8 MHz / fast) = %lu.%02lu\r\n",
               (unsigned long)((uint64_t)cycles_to_us(c8) * 100U /
                               (cycles_to_us(c72) ? cycles_to_us(c72) : 1U)),
               (unsigned long)(((uint64_t)cycles_to_us(c8) * 10000U /
                                (cycles_to_us(c72) ? cycles_to_us(c72) : 1U)) % 100U));
    }

    while (1)
    {
        HAL_GPIO_TogglePin(LED_GPIO_PORT, LED_PIN);
        HAL_Delay(500);
    }
}

static uint32_t measure_loop(void)
{
    volatile uint32_t x = 0;
    uint32_t start = DWT->CYCCNT;
    for (uint32_t i = 0; i < 20000U; i++)
    {
        x += i;
    }
    __asm volatile("" ::: "memory");
    return DWT->CYCCNT - start;
}

static uint32_t cycles_to_us(uint32_t cycles)
{
    uint32_t mhz = (uint32_t)(SystemCoreClock / 1000000U);
    return (mhz == 0U) ? 0U : (cycles / mhz);
}

static uint32_t rcc_pll_mul(void)
{
    uint32_t mul = (RCC->CFGR & RCC_CFGR_PLLMULL) >> 18;
    return (mul == 0x0FU) ? 16U : (mul + 2U); /* PLLMULL=1111 表示 ×16 */
}

static void Clock_To72(void)
{
    /* 尝试 HSE 8 MHz */
    RCC->CR |= RCC_CR_HSEON;
    for (volatile uint32_t i = 0; i < 200000U; i++)
    {
        if (RCC->CR & RCC_CR_HSERDY)
        {
            break;
        }
    }

    FLASH->ACR = FLASH_ACR_PRFTBE | FLASH_ACR_LATENCY_2;

    if (RCC->CR & RCC_CR_HSERDY)
    {
        /* HSE 8 MHz × 9 = 72 MHz */
        RCC->CFGR &= ~(RCC_CFGR_SW | RCC_CFGR_HPRE | RCC_CFGR_PPRE1 |
                       RCC_CFGR_PPRE2 | RCC_CFGR_PLLSRC | RCC_CFGR_PLLMULL);
        RCC->CFGR |= RCC_CFGR_HPRE_DIV1 | RCC_CFGR_PPRE1_DIV2 |
                     RCC_CFGR_PPRE2_DIV1 | RCC_CFGR_PLLSRC | RCC_CFGR_PLLMULL9;

        RCC->CR |= RCC_CR_PLLON;
        while ((RCC->CR & RCC_CR_PLLRDY) == 0U) {}

        RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_PLL;
        while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL) {}

        SystemCoreClock = 72000000UL;
        printf("[demo-21] HSE ready, PLL = 8 MHz x 9 = 72 MHz\r\n");
    }
    else
    {
        /* 回退：HSI/2 × 16 = 64 MHz（HSI 无法达到 72 MHz） */
        RCC->CFGR &= ~(RCC_CFGR_SW | RCC_CFGR_HPRE | RCC_CFGR_PPRE1 |
                       RCC_CFGR_PPRE2 | RCC_CFGR_PLLSRC | RCC_CFGR_PLLMULL);
        RCC->CFGR |= RCC_CFGR_HPRE_DIV1 | RCC_CFGR_PPRE1_DIV2 |
                     RCC_CFGR_PPRE2_DIV1 | RCC_CFGR_PLLMULL16;

        RCC->CR |= RCC_CR_PLLON;
        while ((RCC->CR & RCC_CR_PLLRDY) == 0U) {}

        RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_PLL;
        while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL) {}

        SystemCoreClock = 64000000UL;
        printf("[demo-21] HSE not ready, fallback HSI/2 x 16 = 64 MHz\r\n");
    }

    /* SysTick 重载值按新频率重算，否则 HAL_Delay 会快 8~9 倍 */
    HAL_InitTick(TICK_INT_PRIORITY);
}

static void SystemClock_Config_HSI8(void)
{
    RCC->CFGR &= ~RCC_CFGR_SW;
    RCC->CFGR |= RCC_CFGR_SW_HSI;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_HSI) {}

    RCC->CFGR &= ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2);
    SystemCoreClock = 8000000;
}

static void DWT_Init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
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

void SysTick_Handler(void)
{
    HAL_IncTick();
}

void Error_Handler(void)
{
    __disable_irq();
    while (1) {}
}

/**
 * demo-09-hardfault：故意访问非法地址，在 HardFault_Handler 取栈帧 PC/LR
 *
 * Cortex-M3 异常进入时硬件自动压栈 r0/r1/r2/r3/r12/lr/pc/xpsr。
 * 用 naked 汇编取 MSP/PSP，交给 C 函数打印 PC、LR、CFSR、HFSR、BFAR。
 * 然后用 addr2line 把 PC 映射回源码行。
 *
 * 注意：0x20000000 是 SRAM 起始地址，写它不会 fault。
 * 这里用未映射的 0x30000000 触发精确 BusFault（PRECISERR + BFARVALID）。
 */
#include "main.h"

#include <stdio.h>
#include <string.h>

static UART_HandleTypeDef huart1;

static void SystemClock_Config(void);
static void GPIO_Init(void);
static void USART1_Init(void);
static void uart_send(const char *s);

/* 用 noinline 保证 addr2line 能定位到这一行 */
__attribute__((noinline)) static void trigger_bad_write(void)
{
    volatile uint32_t *p = (volatile uint32_t *)FAULT_ADDR;
    __asm volatile("" ::: "memory");
    *p = 0xDEADBEEFUL;
    __asm volatile("" ::: "memory");
}

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    GPIO_Init();
    USART1_Init();

    printf("\r\n[demo-09] HardFault demo\r\n");
    printf("[demo-09] will write 0x%08lX in 1 s...\r\n", (unsigned long)FAULT_ADDR);

    HAL_GPIO_WritePin(LED_GPIO_PORT, LED_PIN, GPIO_PIN_RESET);
    HAL_Delay(1000);

    trigger_bad_write();

    /* 不应到达 */
    printf("[demo-09] ERROR: no fault?\r\n");
    while (1) {}
}

/* 异常入口：取正确栈指针后跳到 C 处理函数 */
__attribute__((naked, used)) void HardFault_Handler(void)
{
    __asm volatile(
        "tst lr, #4        \n"
        "ite eq            \n"
        "mrseq r0, msp     \n"
        "mrsne r0, psp     \n"
        "mov r1, lr        \n"
        "b hard_fault_c    \n");
}

__attribute__((used)) void hard_fault_c(uint32_t *frame, uint32_t exc_return)
{
    char buf[160];
    uint32_t cfsr  = SCB->CFSR;
    uint32_t hfsr  = SCB->HFSR;
    uint32_t bfar  = SCB->BFAR;
    uint32_t mmfar = SCB->MMFAR;

    uart_send("\r\n==============================\r\n");
    uart_send("[fault] HardFault\r\n");

    snprintf(buf, sizeof(buf), "[fault] PC=0x%08lX LR=0x%08lX xPSR=0x%08lX EXC_RETURN=0x%08lX\r\n",
             (unsigned long)frame[6], (unsigned long)frame[5],
             (unsigned long)frame[7], (unsigned long)exc_return);
    uart_send(buf);

    snprintf(buf, sizeof(buf), "[fault] CFSR=0x%08lX HFSR=0x%08lX BFAR=0x%08lX MMFAR=0x%08lX\r\n",
             (unsigned long)cfsr, (unsigned long)hfsr,
             (unsigned long)bfar, (unsigned long)mmfar);
    uart_send(buf);

    if (cfsr & (1UL << 9))
    {
        uart_send("[fault] PRECISERR: precise data bus error\r\n");
    }
    if (cfsr & (1UL << 10))
    {
        uart_send("[fault] IMPRECISERR: imprecise bus error\r\n");
    }
    if (cfsr & (1UL << 15))
    {
        uart_send("[fault] BFARVALID: BFAR holds fault address\r\n");
    }
    if (cfsr & (1UL << 7))
    {
        uart_send("[fault] MMARVALID: MMFAR holds fault address\r\n");
    }
    if (hfsr & (1UL << 30))
    {
        uart_send("[fault] FORCED: escalated from configurable fault\r\n");
    }

    uart_send("[fault] addr2line -e .pio/build/bluepill_f103c8/firmware.elf 0x");
    snprintf(buf, sizeof(buf), "%08lX\r\n", (unsigned long)frame[6]);
    uart_send(buf);
    uart_send("==============================\r\n");

    __disable_irq();
    while (1) {}
}

static void uart_send(const char *s)
{
    HAL_UART_Transmit(&huart1, (uint8_t *)s, (uint16_t)strlen(s), 100);
}

static void GPIO_Init(void)
{
    LED_GPIO_CLK_ENABLE();
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin   = LED_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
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

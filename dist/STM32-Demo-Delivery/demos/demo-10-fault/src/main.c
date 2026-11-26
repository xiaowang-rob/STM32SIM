/**
 * demo-10-fault：三类故障注入（编译期 -D 宏切换）
 *
 * ① -DFAULT_CLOCK：关闭 GPIOA 时钟后再配置 PA2，外部 LED 永远不亮，
 *    但 PC13 仍闪烁，证明 CPU 正常 —— 定位路径：先查时钟使能。
 * ② -DFAULT_STACK：局部 256 B 数组 + 深递归，1 KB 栈溢出；
 *    PC13 停止闪烁/进入 HardFault —— 定位路径：查 SP、调用栈、map 文件。
 * ③ -DFAULT_PRIO：TIM2(100 Hz) 与 TIM3(1 kHz) 配成同一抢占优先级，
 *    TIM2 ISR 忙等 2 ms，TIM3 无法打断 —— 逻辑分析仪看 PA3 边沿被推迟。
 *    加 -DFAULT_PRIO_FIXED 改为不同抢占优先级即可验证修复。
 *
 * 默认 platformio.ini 使用 -DFAULT_CLOCK；切换方式见 README。
 */
#include "main.h"

#include <stdio.h>

static UART_HandleTypeDef huart1;
static TIM_HandleTypeDef htim2;
static TIM_HandleTypeDef htim3;
static volatile uint32_t g_tim2_ticks = 0;
static volatile uint32_t g_tim3_ticks = 0;

static void SystemClock_Config(void);
static void GPIO_Init(void);
static void USART1_Init(void);
static void Fault_ClockCase(void);
static void Fault_StackCase(void);
static uint32_t recurse(uint32_t depth);
static void Fault_PrioCase(void);
static void TIM2_Init(void);
static void TIM3_Init(void);

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    USART1_Init();

#if defined(FAULT_CLOCK)
    printf("\r\n[demo-10] FAULT_CLOCK: GPIOA clock disabled before PA2 init\r\n");
    printf("[demo-10] PC13 keeps blinking, external LED on PA2 stays off\r\n");
    Fault_ClockCase();
#elif defined(FAULT_STACK)
    printf("\r\n[demo-10] FAULT_STACK: 256-byte locals + deep recursion\r\n");
    printf("[demo-10] expect HardFault / PC13 stops\r\n");
    Fault_StackCase();
#elif defined(FAULT_PRIO)
    printf("\r\n[demo-10] FAULT_PRIO: TIM2/TIM3 %s preemption\r\n",
#ifdef FAULT_PRIO_FIXED
           "different"
#else
           "same"
#endif
    );
    Fault_PrioCase();
#else
#error "Select one of -DFAULT_CLOCK / -DFAULT_STACK / -DFAULT_PRIO"
#endif

    while (1) {}
}

/* ---------------- ① 时钟故障 ---------------- */
__attribute__((unused)) static void Fault_ClockCase(void)
{
    /* 故障注入：把 GPIOA 时钟关掉，再配置 PA2。写寄存器无效。 */
    __HAL_RCC_GPIOA_CLK_DISABLE();

    GPIO_InitTypeDef gpio = {0};
    gpio.Pin   = FAULT_LED_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(FAULT_LED_PORT, &gpio);
    HAL_GPIO_WritePin(FAULT_LED_PORT, FAULT_LED_PIN, GPIO_PIN_SET);

    /* PC13 在 GPIOC，时钟正常：用它证明 CPU 仍在运行 */
    LED_GPIO_CLK_ENABLE();
    gpio.Pin  = LED_PIN;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    HAL_GPIO_Init(LED_GPIO_PORT, &gpio);

    while (1)
    {
        HAL_GPIO_TogglePin(LED_GPIO_PORT, LED_PIN);
        HAL_Delay(500);
    }
}

/* ---------------- ② 栈溢出 ---------------- */
static uint32_t recurse(uint32_t depth)
{
    volatile uint8_t buf[256];
    buf[0] = (uint8_t)depth;
    if (depth < 200U)
    {
        return recurse(depth + 1U) + buf[0];
    }
    return buf[0];
}

__attribute__((unused)) static void Fault_StackCase(void)
{
    LED_GPIO_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin   = LED_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    HAL_GPIO_Init(LED_GPIO_PORT, &gpio);
    HAL_GPIO_WritePin(LED_GPIO_PORT, LED_PIN, GPIO_PIN_RESET);

    printf("[demo-10] recursing...\r\n");
    uint32_t v = recurse(0);
    printf("[demo-10] unexpected return: %lu\r\n", (unsigned long)v);
    while (1) {}
}

/* ---------------- ③ 优先级故障 ---------------- */
__attribute__((unused)) static void Fault_PrioCase(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    LED_GPIO_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};
    gpio.Pin   = FAULT_LED_PIN | FAULT_IRQ_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(FAULT_LED_PORT, &gpio);
    HAL_GPIO_WritePin(FAULT_LED_PORT, FAULT_LED_PIN | FAULT_IRQ_PIN, GPIO_PIN_RESET);

    gpio.Pin  = LED_PIN;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    HAL_GPIO_Init(LED_GPIO_PORT, &gpio);

    TIM2_Init(); /* 100 Hz，低优先级 */
    TIM3_Init(); /* 1 kHz，高优先级 */

    uint32_t last = 0;
    while (1)
    {
        if (g_tim2_ticks != last && (g_tim2_ticks % 50U) == 0U)
        {
            last = g_tim2_ticks;
            printf("[demo-10] tim2=%lu tim3=%lu\r\n",
                   (unsigned long)g_tim2_ticks, (unsigned long)g_tim3_ticks);
        }
    }
}

static void TIM2_Init(void)
{
    __HAL_RCC_TIM2_CLK_ENABLE();
    htim2.Instance               = TIM2;
    htim2.Init.Prescaler         = 7;
    htim2.Init.CounterMode       = TIM_COUNTERMODE_UP;
    htim2.Init.Period            = 9999; /* 8 MHz / 8 / 10000 = 100 Hz */
    htim2.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    HAL_TIM_Base_Init(&htim2);

#ifdef FAULT_PRIO_FIXED
    HAL_NVIC_SetPriority(TIM2_IRQn, 3, 0); /* 低优先级 */
#else
    HAL_NVIC_SetPriority(TIM2_IRQn, 3, 0); /* 与 TIM3 相同 */
#endif
    HAL_NVIC_EnableIRQ(TIM2_IRQn);
    HAL_TIM_Base_Start_IT(&htim2);
}

static void TIM3_Init(void)
{
    __HAL_RCC_TIM3_CLK_ENABLE();
    htim3.Instance               = TIM3;
    htim3.Init.Prescaler         = 7;
    htim3.Init.CounterMode       = TIM_COUNTERMODE_UP;
    htim3.Init.Period            = 999; /* 1 kHz */
    htim3.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
    HAL_TIM_Base_Init(&htim3);

#ifdef FAULT_PRIO_FIXED
    HAL_NVIC_SetPriority(TIM3_IRQn, 1, 0); /* 高优先级，可打断 TIM2 */
#else
    HAL_NVIC_SetPriority(TIM3_IRQn, 3, 0); /* 与 TIM2 相同，不能打断 */
#endif
    HAL_NVIC_EnableIRQ(TIM3_IRQn);
    HAL_TIM_Base_Start_IT(&htim3);
}

void TIM2_IRQHandler(void)
{
    if (__HAL_TIM_GET_FLAG(&htim2, TIM_FLAG_UPDATE) != RESET)
    {
        __HAL_TIM_CLEAR_FLAG(&htim2, TIM_FLAG_UPDATE);
        g_tim2_ticks++;
        HAL_GPIO_WritePin(FAULT_LED_PORT, FAULT_LED_PIN, GPIO_PIN_SET);
        /* 约 2 ms 忙等（8 MHz，约 16000 次空循环） */
        for (volatile uint32_t i = 0; i < 16000U; i++) {}
        HAL_GPIO_WritePin(FAULT_LED_PORT, FAULT_LED_PIN, GPIO_PIN_RESET);
    }
}

void TIM3_IRQHandler(void)
{
    if (__HAL_TIM_GET_FLAG(&htim3, TIM_FLAG_UPDATE) != RESET)
    {
        __HAL_TIM_CLEAR_FLAG(&htim3, TIM_FLAG_UPDATE);
        g_tim3_ticks++;
        HAL_GPIO_TogglePin(FAULT_IRQ_PORT, FAULT_IRQ_PIN);
    }
}

/* 栈溢出/故障时停在这里，PC13 停止闪烁 */
void HardFault_Handler(void)
{
    __disable_irq();
    while (1) {}
}

__attribute__((unused)) static void GPIO_Init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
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

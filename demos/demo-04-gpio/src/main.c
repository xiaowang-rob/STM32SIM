/**
 * demo-04-gpio：GPIO 输入 + 20 ms 扫描消抖 + 三档状态机
 *
 * 按键 PA1（内部上拉，按下接地）循环切换：
 *   常亮 -> 1 Hz 慢闪 -> 熄灭 -> 常亮 ...
 * 外部 LED PA2（高电平点亮，串 220Ω 到 GND）。
 * 所有延时不使用 HAL_Delay，LED 闪烁与按键扫描均由 HAL_GetTick 非阻塞调度。
 */
#include "main.h"

#include <stdio.h>

typedef enum
{
    MODE_ON = 0,
    MODE_BLINK,
    MODE_OFF,
    MODE_COUNT
} led_mode_t;

static const char *mode_name[MODE_COUNT] = {"ON", "BLINK_1HZ", "OFF"};

static UART_HandleTypeDef huart1;
static led_mode_t g_mode = MODE_ON;
static uint32_t g_press_count = 0;
static uint32_t g_last_blink = 0;
static uint8_t g_blink_level = 1;

static void SystemClock_Config(void);
static void GPIO_Init(void);
static void USART1_Init(void);
static void App_PrintState(void);

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    GPIO_Init();
    USART1_Init();

    printf("\r\n[demo-04] GPIO debounce demo, scan period = 20 ms\r\n");
    printf("[demo-04] mode=ON count=0\r\n");

    /* 20 ms 周期扫描。stable_cnt 连续 2 次相同才认为稳定（约 40 ms）。 */
    uint32_t next_scan = HAL_GetTick();
    uint8_t raw_prev = 1;
    uint8_t stable_level = 1;
    uint8_t stable_cnt = 0;

    while (1)
    {
        uint32_t now = HAL_GetTick();

        if ((int32_t)(now - next_scan) >= 0)
        {
            next_scan += 20;

            uint8_t raw = (HAL_GPIO_ReadPin(BTN_PORT, BTN_PIN) == GPIO_PIN_SET) ? 1 : 0;
            if (raw != raw_prev)
            {
                raw_prev = raw;
                stable_cnt = 0;
            }
            else if (stable_cnt < 2)
            {
                stable_cnt++;
            }

            if (stable_cnt >= 2 && raw != stable_level)
            {
                stable_level = raw;
                if (stable_level == 0) /* 稳定按下 */
                {
                    g_press_count++;
                    g_mode = (led_mode_t)((g_mode + 1) % MODE_COUNT);
                    App_PrintState();
                }
            }
        }

        /* 输出级 */
        switch (g_mode)
        {
        case MODE_ON:
            HAL_GPIO_WritePin(EXT_LED_PORT, EXT_LED_PIN, GPIO_PIN_SET);
            HAL_GPIO_WritePin(LED_GPIO_PORT, LED_PIN, GPIO_PIN_RESET); /* 板载低电平点亮 */
            break;

        case MODE_BLINK:
            if ((int32_t)(now - g_last_blink) >= 500)
            {
                g_last_blink = now;
                g_blink_level = !g_blink_level;
                HAL_GPIO_WritePin(EXT_LED_PORT, EXT_LED_PIN,
                                  g_blink_level ? GPIO_PIN_SET : GPIO_PIN_RESET);
                HAL_GPIO_WritePin(LED_GPIO_PORT, LED_PIN,
                                  g_blink_level ? GPIO_PIN_RESET : GPIO_PIN_SET);
            }
            break;

        case MODE_OFF:
        default:
            HAL_GPIO_WritePin(EXT_LED_PORT, EXT_LED_PIN, GPIO_PIN_RESET);
            HAL_GPIO_WritePin(LED_GPIO_PORT, LED_PIN, GPIO_PIN_SET);
            break;
        }
    }
}

static void App_PrintState(void)
{
    printf("[demo-04] mode=%s count=%lu t=%lu ms\r\n",
           mode_name[g_mode], (unsigned long)g_press_count,
           (unsigned long)HAL_GetTick());
}

static void GPIO_Init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    LED_GPIO_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};

    /* PA1：内部上拉输入 */
    gpio.Pin  = BTN_PIN;
    gpio.Mode = GPIO_MODE_INPUT;
    gpio.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(BTN_PORT, &gpio);

    /* PA2：推挽输出，初始熄灭 */
    gpio.Pin   = EXT_LED_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(EXT_LED_PORT, &gpio);
    HAL_GPIO_WritePin(EXT_LED_PORT, EXT_LED_PIN, GPIO_PIN_RESET);

    /* PC13：板载 LED */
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

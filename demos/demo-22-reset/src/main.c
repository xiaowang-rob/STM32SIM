/**
 * demo-22-reset：复位源、参数版本 + CRC 校验、WWDG 触发复位
 *
 * 参数区：Flash 最后一页 0x0800FC00，结构为 magic/version/len/value/boot_count/crc32。
 * 启动时读取并校验；magic/version/len/CRC 任一不符则回退默认值并重写。
 * 首次启动 boot_count=0：写入 boot_count=1 后触发 WWDG 复位。
 * 复位后打印 RCC->CSR 的 WWDG 标志，重新读取参数，参数保持。
 *
 * -DPARAM_INJECT_BAD：每次启动故意破坏 magic，演示非法参数回退。
 */
#include "main.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

typedef struct
{
    uint32_t magic;
    uint16_t version;
    uint16_t len;
    uint32_t value;
    uint32_t boot_count;
    uint32_t crc;
} params_t;

static UART_HandleTypeDef huart1;
static WWDG_HandleTypeDef hwwdg;

static void SystemClock_Config(void);
static void GPIO_Init(void);
static void USART1_Init(void);
static void print_reset_source(void);
static uint32_t crc32_calc(const uint8_t *data, uint32_t len);
static int params_load(params_t *params);
static int params_store(const params_t *params);
static void wdg_trigger_reset(void);

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    GPIO_Init();
    USART1_Init();

    print_reset_source();

    params_t params;
    int valid = params_load(&params);

    printf("[demo-22] params: valid=%d magic=0x%08lX version=%u len=%u value=%lu boot=%lu crc=0x%08lX\r\n",
           valid, (unsigned long)params.magic, (unsigned)params.version,
           (unsigned)params.len, (unsigned long)params.value,
           (unsigned long)params.boot_count, (unsigned long)params.crc);

    if (params.boot_count == 0U)
    {
        printf("[demo-22] first boot, persist boot_count and trigger WWDG reset\r\n");
        params.boot_count = 1U;
        params.crc = crc32_calc((const uint8_t *)&params, offsetof(params_t, crc));
        if (params_store(&params) == 0)
        {
            printf("[demo-22] params written to Flash\r\n");
        }
        else
        {
            printf("[demo-22] params write FAILED\r\n");
        }

        wdg_trigger_reset();
    }

    printf("[demo-22] recovered after reset, params retained, running\r\n");

    uint32_t last = 0;
    while (1)
    {
        HAL_GPIO_TogglePin(LED_GPIO_PORT, LED_PIN);
        HAL_Delay(500);

        uint32_t now = HAL_GetTick() / 5000U;
        if (now != last)
        {
            last = now;
            printf("[demo-22] running: value=%lu boot_count=%lu\r\n",
                   (unsigned long)params.value, (unsigned long)params.boot_count);
        }
    }
}

static void wdg_trigger_reset(void)
{
    __HAL_RCC_WWDG_CLK_ENABLE();

    hwwdg.Instance       = WWDG;
    hwwdg.Init.Prescaler = WWDG_PRESCALER_8;
    hwwdg.Init.Window    = 0x5F;
    hwwdg.Init.Counter   = 0x7F;
    hwwdg.Init.EWIMode   = WWDG_EWI_DISABLE;
    if (HAL_WWDG_Init(&hwwdg) != HAL_OK)
    {
        Error_Handler();
    }

    /* 等待进入可喂窗口，喂一次，然后停止喂狗等待复位 */
    HAL_Delay(200);
    HAL_WWDG_Refresh(&hwwdg);
    printf("[demo-22] stop feeding WWDG\r\n");

    while (1) {}
}

static int params_load(params_t *params)
{
    memcpy(params, (const void *)PARAM_ADDR, sizeof(*params));

#ifdef PARAM_INJECT_BAD
    params->magic = 0xDEADBEEFUL;
#endif

    uint32_t crc = crc32_calc((const uint8_t *)params, offsetof(params_t, crc));
    if (params->magic != PARAM_MAGIC || params->version != PARAM_VERSION ||
        params->len != sizeof(params_t) || params->crc != crc)
    {
        printf("[demo-22] params invalid -> defaults\r\n");
        memset(params, 0, sizeof(*params));
        params->magic = PARAM_MAGIC;
        params->version = PARAM_VERSION;
        params->len = sizeof(params_t);
        params->value = PARAM_DEFAULT_VALUE;
        params->boot_count = 0;
        params->crc = crc32_calc((const uint8_t *)params, offsetof(params_t, crc));
        (void)params_store(params);
        return 0;
    }

    return 1;
}

static int params_store(const params_t *params)
{
    HAL_FLASH_Unlock();

    FLASH_EraseInitTypeDef erase = {0};
    erase.TypeErase   = FLASH_TYPEERASE_PAGES;
    erase.PageAddress = PARAM_ADDR;
    erase.NbPages     = 1;
    uint32_t page_error = 0;
    if (HAL_FLASHEx_Erase(&erase, &page_error) != HAL_OK)
    {
        HAL_FLASH_Lock();
        return -1;
    }

    const uint32_t *words = (const uint32_t *)params;
    for (uint32_t i = 0; i < sizeof(*params) / 4U; i++)
    {
        if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, PARAM_ADDR + i * 4U,
                              words[i]) != HAL_OK)
        {
            HAL_FLASH_Lock();
            return -2;
        }
    }

    HAL_FLASH_Lock();

    params_t verify;
    memcpy(&verify, (const void *)PARAM_ADDR, sizeof(verify));
    return (memcmp(&verify, params, sizeof(verify)) == 0) ? 0 : -3;
}

static uint32_t crc32_calc(const uint8_t *data, uint32_t len)
{
    uint32_t crc = 0xFFFFFFFFUL;
    for (uint32_t i = 0; i < len; i++)
    {
        crc ^= data[i];
        for (uint8_t b = 0; b < 8; b++)
        {
            crc = (crc & 1U) ? ((crc >> 1) ^ 0xEDB88320UL) : (crc >> 1);
        }
    }
    return ~crc;
}

static void print_reset_source(void)
{
    uint32_t csr = RCC->CSR;
    printf("\r\n[demo-22] RCC->CSR=0x%08lX\r\n", (unsigned long)csr);

    if (csr & RCC_CSR_WWDGRSTF)
    {
        printf("[demo-22] reset source: WWDG\r\n");
    }
    if (csr & RCC_CSR_IWDGRSTF)
    {
        printf("[demo-22] reset source: IWDG\r\n");
    }
    if (csr & RCC_CSR_SFTRSTF)
    {
        printf("[demo-22] reset source: software\r\n");
    }
    if (csr & RCC_CSR_PORRSTF)
    {
        printf("[demo-22] reset source: POR/PDR\r\n");
    }
    if (csr & RCC_CSR_PINRSTF)
    {
        printf("[demo-22] reset source: NRST pin\r\n");
    }
    if (csr & RCC_CSR_LPWRRSTF)
    {
        printf("[demo-22] reset source: low power\r\n");
    }

    __HAL_RCC_CLEAR_RESET_FLAGS();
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

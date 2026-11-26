/**
 * demo-28-recovery：系统级故障演练与降级恢复
 *
 * ① I2C/传感器故障：连续 3 次读失败 -> sensor lost；每秒重连，恢复后继续上报。
 * ② 参数保持：参数存 Flash 最后一页，带 magic/version/len/CRC32；非法回退默认值。
 * ③ WWDG 复位：主循环每 200 ms 喂狗；-DWWDG_FAULT 在 5 s 后停止喂狗，
 *    约 262 ms 后复位；复位后打印 WWDG 复位源并继续运行。
 *
 * 串口每 1 s 输出传感器状态、参数值、错误计数。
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

static I2C_HandleTypeDef hi2c1;
static UART_HandleTypeDef huart1;
static WWDG_HandleTypeDef hwwdg;

static params_t g_params;
static uint8_t g_sensor_ok = 0;
static uint8_t g_fail_count = 0;
static uint32_t g_errors = 0;
static uint32_t g_reconnects = 0;
static int16_t g_ax = 0, g_ay = 0, g_az = 0;
static uint32_t g_boot_time = 0;

static void SystemClock_Config(void);
static void GPIO_Init(void);
static void USART1_Init(void);
static void I2C1_Init(void);
static void WWDG_Init(void);
static void print_reset_source(void);
static uint32_t crc32_calc(const uint8_t *data, uint32_t len);
static int params_load(params_t *params);
static int params_store(const params_t *params);
static int mpu_init(void);
static int mpu_read(uint8_t reg, uint8_t *buf, uint16_t len);
static void i2c_recover(void);
static void sensor_poll(void);
static void print_status(void);
static int16_t be16(const uint8_t *p);

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    GPIO_Init();
    USART1_Init();
    I2C1_Init();
    print_reset_source();

    int valid = params_load(&g_params);
    printf("[demo-28] params valid=%d value=%lu boot=%lu\r\n",
           valid, (unsigned long)g_params.value, (unsigned long)g_params.boot_count);

    g_sensor_ok = (uint8_t)mpu_init();
    printf("[demo-28] sensor init %s\r\n", g_sensor_ok ? "OK" : "FAILED");

#ifdef WWDG_FAULT
    if (g_params.boot_count == 0U)
    {
        g_params.boot_count = 1U;
        g_params.crc = crc32_calc((const uint8_t *)&g_params, offsetof(params_t, crc));
        (void)params_store(&g_params);
    }
#endif

    WWDG_Init();
    g_boot_time = HAL_GetTick();

    uint32_t last_read = 0;
    uint32_t last_feed = HAL_GetTick();
    uint32_t last_print = 0;
    uint32_t last_retry = 0;

    while (1)
    {
        uint32_t now = HAL_GetTick();

        if ((uint32_t)(now - last_read) >= 100U)
        {
            last_read = now;
            sensor_poll();
        }

        if (!g_sensor_ok && (uint32_t)(now - last_retry) >= 1000U)
        {
            last_retry = now;
            if (mpu_init())
            {
                g_sensor_ok = 1;
                g_reconnects++;
                printf("[demo-28] sensor recovered (reconnects=%lu)\r\n",
                       (unsigned long)g_reconnects);
            }
        }

#ifdef WWDG_FAULT
        /* 5 秒后停止喂狗，等待 WWDG 复位；复位后 boot_count=1，不再触发 */
        if ((uint32_t)(now - g_boot_time) < 5000U)
        {
            if ((uint32_t)(now - last_feed) >= 200U)
            {
                last_feed = now;
                HAL_WWDG_Refresh(&hwwdg);
            }
        }
#else
        if ((uint32_t)(now - last_feed) >= 200U)
        {
            last_feed = now;
            HAL_WWDG_Refresh(&hwwdg);
        }
#endif

        if ((uint32_t)(now - last_print) >= 1000U)
        {
            last_print = now;
            print_status();
            HAL_GPIO_TogglePin(LED_GPIO_PORT, LED_PIN);
        }
    }
}

static void sensor_poll(void)
{
    if (!g_sensor_ok)
    {
        return;
    }

    uint8_t raw[6];
    if (mpu_read(0x3B, raw, sizeof(raw)) == 0)
    {
        g_ax = be16(&raw[0]);
        g_ay = be16(&raw[2]);
        g_az = be16(&raw[4]);
        g_fail_count = 0;
        return;
    }

    g_errors++;
    i2c_recover();
    if (++g_fail_count >= 3U)
    {
        g_sensor_ok = 0;
        printf("[demo-28] sensor lost, errors=%lu\r\n", (unsigned long)g_errors);
    }
}

static void print_status(void)
{
    if (g_sensor_ok)
    {
        printf("[demo-28] sensor=OK ax=%dmg ay=%dmg az=%dmg errors=%lu reconnects=%lu params=%lu boot=%lu\r\n",
               (int)((int32_t)g_ax * 1000 / 16384),
               (int)((int32_t)g_ay * 1000 / 16384),
               (int)((int32_t)g_az * 1000 / 16384),
               (unsigned long)g_errors, (unsigned long)g_reconnects,
               (unsigned long)g_params.value, (unsigned long)g_params.boot_count);
    }
    else
    {
        printf("[demo-28] sensor=LOST errors=%lu reconnects=%lu params=%lu boot=%lu\r\n",
               (unsigned long)g_errors, (unsigned long)g_reconnects,
               (unsigned long)g_params.value, (unsigned long)g_params.boot_count);
    }
}

static int mpu_init(void)
{
    uint8_t who = 0;
    if (mpu_read(MPU6050_WHO_AM_I, &who, 1) != 0 || who != MPU6050_WHO_AM_I_VAL)
    {
        i2c_recover();
        return 0;
    }

    if (HAL_I2C_Mem_Write(&hi2c1, MPU6050_ADDR, 0x6B, I2C_MEMADD_SIZE_8BIT,
                          (uint8_t[]){0x00}, 1, 20) != HAL_OK) return 0;
    if (HAL_I2C_Mem_Write(&hi2c1, MPU6050_ADDR, 0x19, I2C_MEMADD_SIZE_8BIT,
                          (uint8_t[]){9}, 1, 20) != HAL_OK) return 0;
    return 1;
}

static int mpu_read(uint8_t reg, uint8_t *buf, uint16_t len)
{
    for (uint32_t i = 0; i < 3U; i++)
    {
        if (HAL_I2C_Mem_Read(&hi2c1, MPU6050_ADDR, reg, I2C_MEMADD_SIZE_8BIT,
                             buf, len, 20) == HAL_OK)
        {
            return 0;
        }
        i2c_recover();
    }
    return -1;
}

static void i2c_recover(void)
{
    HAL_I2C_DeInit(&hi2c1);
    I2C1_Init();
}

static void WWDG_Init(void)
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
        memset(params, 0, sizeof(*params));
        params->magic = PARAM_MAGIC;
        params->version = PARAM_VERSION;
        params->len = sizeof(params_t);
        params->value = 1000;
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
    return 0;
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
    printf("\r\n[demo-28] RCC->CSR=0x%08lX", (unsigned long)csr);
    if (csr & RCC_CSR_WWDGRSTF) printf(" WWDG");
    if (csr & RCC_CSR_IWDGRSTF) printf(" IWDG");
    if (csr & RCC_CSR_SFTRSTF) printf(" SOFTWARE");
    if (csr & RCC_CSR_PORRSTF) printf(" POR");
    if (csr & RCC_CSR_PINRSTF) printf(" PIN");
    printf("\r\n");
    __HAL_RCC_CLEAR_RESET_FLAGS();
}

static int16_t be16(const uint8_t *p)
{
    return (int16_t)(((uint16_t)p[0] << 8) | p[1]);
}

static void I2C1_Init(void)
{
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_I2C1_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};
    gpio.Pin   = I2C_SCL_PIN | I2C_SDA_PIN;
    gpio.Mode  = GPIO_MODE_AF_OD;
    gpio.Pull  = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(I2C_PORT, &gpio);

    hi2c1.Instance             = I2C1;
    hi2c1.Init.ClockSpeed      = 100000;
    hi2c1.Init.DutyCycle       = I2C_DUTYCYCLE_2;
    hi2c1.Init.OwnAddress1     = 0;
    hi2c1.Init.AddressingMode  = I2C_ADDRESSINGMODE_7BIT;
    hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    hi2c1.Init.OwnAddress2     = 0;
    hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    hi2c1.Init.NoStretchMode   = I2C_NOSTRETCH_DISABLE;
    if (HAL_I2C_Init(&hi2c1) != HAL_OK)
    {
        Error_Handler();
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

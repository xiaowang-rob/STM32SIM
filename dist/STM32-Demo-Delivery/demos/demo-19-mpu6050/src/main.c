/**
 * demo-19-mpu6050：I2C1 + MPU6050，100 Hz 读取三轴
 *
 * PB6 = SCL，PB7 = SDA，7 位地址 0x68（HAL 用 0xD0）。
 * 主循环用 HAL_GetTick 以 100 Hz 读 0x3B 起 14 字节：
 *   accel x/y/z（±2 g，16384 LSB/g）
 *   temp（340 LSB/°C，偏移 36.53）
 *   gyro x/y/z（±250 °/s，131 LSB/(°/s)）
 * 每 10 个样本打印一行（10 Hz）。读失败重试 3 次并恢复总线；
 * 连续 3 次失败判定传感器丢失，之后每秒尝试重新初始化，恢复后继续上报。
 */
#include "main.h"

#include <stdio.h>

static I2C_HandleTypeDef hi2c1;
static TIM_HandleTypeDef htim2;
static UART_HandleTypeDef huart1;

static volatile uint8_t g_sample_flag = 0;
static uint8_t g_sensor_ok = 0;
static uint32_t g_fail_count = 0;
static uint32_t g_error_count = 0;
static uint32_t g_retry_div = 0;
static uint32_t g_print_div = 0;

static void SystemClock_Config(void);
static void GPIO_Init(void);
static void USART1_Init(void);
static void I2C1_Init(void);
static void TIM2_Init(void);
static HAL_StatusTypeDef mpu_init(void);
static HAL_StatusTypeDef mpu_read(uint8_t reg, uint8_t *buf, uint16_t len);
static HAL_StatusTypeDef mpu_write(uint8_t reg, uint8_t value);
static void i2c_bus_clear(void);
static void i2c_recover(void);
static int16_t be16(const uint8_t *p);

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    GPIO_Init();
    USART1_Init();
    I2C1_Init();

    printf("\r\n[demo-19] MPU6050 @ I2C1 PB6/PB7, 100 Hz\r\n");

    if (mpu_init() == HAL_OK)
    {
        g_sensor_ok = 1;
        printf("[demo-19] WHO_AM_I=0x68, sensor ready\r\n");
    }
    else
    {
        printf("[demo-19] sensor init failed, retrying every 1 s\r\n");
    }

    uint32_t last_sample = HAL_GetTick();
    while (1)
    {
        uint32_t now = HAL_GetTick();
        if ((uint32_t)(now - last_sample) < 10U)
        {
            continue;
        }
        last_sample = now;

        if (!g_sensor_ok)
        {
            if (++g_retry_div >= 100U) /* 1 s */
            {
                g_retry_div = 0;
                if (mpu_init() == HAL_OK)
                {
                    g_sensor_ok = 1;
                    g_fail_count = 0;
                    printf("[demo-19] sensor recovered\r\n");
                }
            }
            continue;
        }

        uint8_t raw[14];
        if (mpu_read(MPU6050_ACCEL_XOUT_H, raw, sizeof(raw)) == HAL_OK)
        {
            g_fail_count = 0;

            int16_t ax = be16(&raw[0]);
            int16_t ay = be16(&raw[2]);
            int16_t az = be16(&raw[4]);
            int16_t temp = be16(&raw[6]);
            int16_t gx = be16(&raw[8]);
            int16_t gy = be16(&raw[10]);
            int16_t gz = be16(&raw[12]);

            if (++g_print_div >= 10U)
            {
                g_print_div = 0;
                printf("[demo-19] ax=%dmg ay=%dmg az=%dmg gx=%dmdps gy=%dmdps gz=%dmdps temp=%d.%02dC\r\n",
                       (int)((int32_t)ax * 1000 / 16384),
                       (int)((int32_t)ay * 1000 / 16384),
                       (int)((int32_t)az * 1000 / 16384),
                       (int)((int32_t)gx * 1000 / 131),
                       (int)((int32_t)gy * 1000 / 131),
                       (int)((int32_t)gz * 1000 / 131),
                       (int)((int32_t)temp * 100 / 340 + 3653) / 100,
                       (int)((int32_t)temp * 100 / 340 + 3653) % 100);
            }
        }
        else
        {
            g_error_count++;
            if (++g_fail_count >= 3U)
            {
                g_sensor_ok = 0;
                printf("[demo-19] sensor lost, errors=%lu\r\n", (unsigned long)g_error_count);
            }
            i2c_recover();
        }
    }
}

static HAL_StatusTypeDef mpu_init(void)
{
    uint8_t who = 0;
    HAL_StatusTypeDef st = mpu_read(MPU6050_WHO_AM_I, &who, 1);
    if (st != HAL_OK || who != MPU6050_WHO_AM_I_VAL)
    {
        i2c_recover();
        return HAL_ERROR;
    }

    /* 唤醒，时钟源使用内部 8 MHz */
    if (mpu_write(MPU6050_PWR_MGMT_1, 0x00) != HAL_OK) return HAL_ERROR;
    /* 采样率 1 kHz / (1 + 9) = 100 Hz */
    if (mpu_write(MPU6050_SMPLRT_DIV, 9) != HAL_OK) return HAL_ERROR;
    /* DLPF 44 Hz */
    if (mpu_write(MPU6050_CONFIG, 0x03) != HAL_OK) return HAL_ERROR;
    /* 陀螺 ±250 °/s，加速度 ±2 g */
    if (mpu_write(MPU6050_GYRO_CONFIG, 0x00) != HAL_OK) return HAL_ERROR;
    if (mpu_write(MPU6050_ACCEL_CONFIG, 0x00) != HAL_OK) return HAL_ERROR;
    return HAL_OK;
}

static HAL_StatusTypeDef mpu_write(uint8_t reg, uint8_t value)
{
    return HAL_I2C_Mem_Write(&hi2c1, MPU6050_ADDR, reg, I2C_MEMADD_SIZE_8BIT,
                             &value, 1, 20);
}

static HAL_StatusTypeDef mpu_read(uint8_t reg, uint8_t *buf, uint16_t len)
{
    HAL_StatusTypeDef st = HAL_ERROR;
    for (uint32_t i = 0; i < 3U; i++)
    {
        st = HAL_I2C_Mem_Read(&hi2c1, MPU6050_ADDR, reg,
                              I2C_MEMADD_SIZE_8BIT, buf, len, 20);
        if (st == HAL_OK)
        {
            return HAL_OK;
        }
        i2c_recover();
    }
    return st;
}

/* 真实板总线挂死时：把 SCL/SDA 切成 GPIO，发 9 个 SCL 脉冲释放从机 */
static void i2c_bus_clear(void)
{
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin   = I2C_SCL_PIN | I2C_SDA_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_OD;
    gpio.Pull  = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(I2C_PORT, &gpio);

    for (uint32_t i = 0; i < 9U; i++)
    {
        HAL_GPIO_WritePin(I2C_PORT, I2C_SCL_PIN, GPIO_PIN_RESET);
        for (volatile uint32_t d = 0; d < 100U; d++) {}
        HAL_GPIO_WritePin(I2C_PORT, I2C_SCL_PIN, GPIO_PIN_SET);
        for (volatile uint32_t d = 0; d < 100U; d++) {}
    }
}

static void i2c_recover(void)
{
    i2c_bus_clear();
    HAL_I2C_DeInit(&hi2c1);
    I2C1_Init();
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

static void TIM2_Init(void)
{
    __HAL_RCC_TIM2_CLK_ENABLE();
    htim2.Instance               = TIM2;
    htim2.Init.Prescaler         = 7;
    htim2.Init.CounterMode       = TIM_COUNTERMODE_UP;
    htim2.Init.Period            = 9999; /* 100 Hz */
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
        g_sample_flag = 1;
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

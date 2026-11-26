/**
 * demo-11-analyzer：用逻辑分析仪看 UART 与 I2C 时序
 *
 * 每 500 ms：
 *   1) USART1 发送单字节 0x55（逻辑分析仪测波特率）
 *   2) I2C1 读 MPU6050 WHO_AM_I（0x75，期望 0x68）
 * 逻辑分析仪：D0 = PA9(UART TX)，D1 = PB6(SCL)，D2 = PB7(SDA)。
 * 读失败时重试 3 次，并在每次失败后 DeInit/Init I2C 总线。
 */
#include "main.h"

#include <stdio.h>

static UART_HandleTypeDef huart1;
static I2C_HandleTypeDef hi2c1;
static uint32_t g_ok = 0;
static uint32_t g_fail = 0;

static void SystemClock_Config(void);
static void GPIO_Init(void);
static void USART1_Init(void);
static void I2C1_Init(void);
static HAL_StatusTypeDef mpu_read_who(uint8_t *who);
static void i2c_bus_recover(void);

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    GPIO_Init();
    USART1_Init();
    I2C1_Init();

    printf("\r\n[demo-11] logic analyzer: UART 0x55 + I2C WHO_AM_I\r\n");
    printf("[demo-11] MPU6050 addr=0x%02X reg=0x%02X\r\n", MPU6050_ADDR >> 1, MPU6050_WHO_AM_I);

    while (1)
    {
        uint8_t tx = 0x55;
        HAL_UART_Transmit(&huart1, &tx, 1, 10);

        uint8_t who = 0;
        HAL_StatusTypeDef st = mpu_read_who(&who);
        if (st == HAL_OK && who == MPU6050_WHO_AM_I_VAL)
        {
            g_ok++;
            printf("[demo-11] WHO_AM_I=0x%02X OK ok=%lu fail=%lu\r\n",
                   who, (unsigned long)g_ok, (unsigned long)g_fail);
        }
        else
        {
            g_fail++;
            printf("[demo-11] WHO_AM_I read failed st=%d who=0x%02X fail=%lu\r\n",
                   (int)st, who, (unsigned long)g_fail);
            i2c_bus_recover();
        }

        HAL_Delay(500);
    }
}

static HAL_StatusTypeDef mpu_read_who(uint8_t *who)
{
    HAL_StatusTypeDef st = HAL_ERROR;
    for (uint32_t i = 0; i < 3U; i++)
    {
        st = HAL_I2C_Mem_Read(&hi2c1, MPU6050_ADDR, MPU6050_WHO_AM_I,
                              I2C_MEMADD_SIZE_8BIT, who, 1, 20);
        if (st == HAL_OK)
        {
            return HAL_OK;
        }
        i2c_bus_recover();
    }
    return st;
}

/* 总线挂死时：重新初始化 I2C 外设与引脚；真实板还可补 9 个 SCL 脉冲 */
static void i2c_bus_recover(void)
{
    HAL_I2C_DeInit(&hi2c1);
    I2C1_Init();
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

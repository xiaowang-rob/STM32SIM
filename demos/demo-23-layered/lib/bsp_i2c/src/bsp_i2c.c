#include "bsp_i2c.h"

#include "stm32f1xx_hal.h"

static I2C_HandleTypeDef s_i2c;

static void bus_clear(void)
{
    GPIO_InitTypeDef gpio = {0};
    gpio.Pin   = GPIO_PIN_6 | GPIO_PIN_7;
    gpio.Mode  = GPIO_MODE_OUTPUT_OD;
    gpio.Pull  = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOB, &gpio);

    for (uint32_t i = 0; i < 9U; i++)
    {
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_6, GPIO_PIN_RESET);
        for (volatile uint32_t d = 0; d < 100U; d++) {}
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_6, GPIO_PIN_SET);
        for (volatile uint32_t d = 0; d < 100U; d++) {}
    }
}

void bsp_i2c_init(void)
{
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_I2C1_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};
    gpio.Pin   = GPIO_PIN_6 | GPIO_PIN_7;
    gpio.Mode  = GPIO_MODE_AF_OD;
    gpio.Pull  = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOB, &gpio);

    s_i2c.Instance             = I2C1;
    s_i2c.Init.ClockSpeed      = 100000;
    s_i2c.Init.DutyCycle       = I2C_DUTYCYCLE_2;
    s_i2c.Init.OwnAddress1     = 0;
    s_i2c.Init.AddressingMode  = I2C_ADDRESSINGMODE_7BIT;
    s_i2c.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    s_i2c.Init.OwnAddress2     = 0;
    s_i2c.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    s_i2c.Init.NoStretchMode   = I2C_NOSTRETCH_DISABLE;
    if (HAL_I2C_Init(&s_i2c) != HAL_OK)
    {
        for (;;) {}
    }
}

int bsp_i2c_write_reg(uint8_t dev_addr, uint8_t reg, uint8_t value)
{
    return (HAL_I2C_Mem_Write(&s_i2c, dev_addr, reg, I2C_MEMADD_SIZE_8BIT,
                              &value, 1, 20) == HAL_OK) ? 0 : -1;
}

int bsp_i2c_read_reg(uint8_t dev_addr, uint8_t reg, uint8_t *buf, uint16_t len)
{
    return (HAL_I2C_Mem_Read(&s_i2c, dev_addr, reg, I2C_MEMADD_SIZE_8BIT,
                             buf, len, 20) == HAL_OK) ? 0 : -1;
}

void bsp_i2c_recover(void)
{
    bus_clear();
    HAL_I2C_DeInit(&s_i2c);
    bsp_i2c_init();
}

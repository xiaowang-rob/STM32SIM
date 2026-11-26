#ifndef MAIN_H
#define MAIN_H

#include "stm32f1xx_hal.h"

#define LED_PIN              GPIO_PIN_13
#define LED_GPIO_PORT        GPIOC
#define LED_GPIO_CLK_ENABLE() __HAL_RCC_GPIOC_CLK_ENABLE()

/* I2C1：PB6 SCL / PB7 SDA */
#define I2C_SCL_PIN          GPIO_PIN_6
#define I2C_SDA_PIN          GPIO_PIN_7
#define I2C_PORT             GPIOB

#define MPU6050_ADDR         0xD0U
#define MPU6050_WHO_AM_I     0x75U
#define MPU6050_WHO_AM_I_VAL 0x68U
#define MPU6050_PWR_MGMT_1   0x6BU
#define MPU6050_SMPLRT_DIV   0x19U
#define MPU6050_CONFIG       0x1AU
#define MPU6050_GYRO_CONFIG  0x1BU
#define MPU6050_ACCEL_CONFIG 0x1CU
#define MPU6050_ACCEL_XOUT_H 0x3BU

void Error_Handler(void);

#endif /* MAIN_H */

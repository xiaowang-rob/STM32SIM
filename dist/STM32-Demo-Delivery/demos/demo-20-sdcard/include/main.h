#ifndef MAIN_H
#define MAIN_H

#include "stm32f1xx_hal.h"

#define LED_PIN              GPIO_PIN_13
#define LED_GPIO_PORT        GPIOC
#define LED_GPIO_CLK_ENABLE() __HAL_RCC_GPIOC_CLK_ENABLE()

/* SPI1：PA4 CS / PA5 SCK / PA6 MISO / PA7 MOSI */
#define SD_CS_PIN            GPIO_PIN_4
#define SD_SCK_PIN           GPIO_PIN_5
#define SD_MISO_PIN          GPIO_PIN_6
#define SD_MOSI_PIN          GPIO_PIN_7
#define SD_GPIO_PORT         GPIOA

#define SD_CS_LOW()          HAL_GPIO_WritePin(SD_GPIO_PORT, SD_CS_PIN, GPIO_PIN_RESET)
#define SD_CS_HIGH()         HAL_GPIO_WritePin(SD_GPIO_PORT, SD_CS_PIN, GPIO_PIN_SET)

void Error_Handler(void);

#endif /* MAIN_H */

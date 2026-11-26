#ifndef MAIN_H
#define MAIN_H

#include "stm32f1xx_hal.h"

#define LED_PIN              GPIO_PIN_13
#define LED_GPIO_PORT        GPIOC
#define LED_GPIO_CLK_ENABLE() __HAL_RCC_GPIOC_CLK_ENABLE()

#define REPORT_RATE_HZ       50U
#define FRAME_PAYLOAD_LEN    4U
#define FRAME_TOTAL_LEN      10U
#define CORRUPT_EVERY_N      20U

void Error_Handler(void);

#endif /* MAIN_H */

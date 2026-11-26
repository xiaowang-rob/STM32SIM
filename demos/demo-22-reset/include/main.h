#ifndef MAIN_H
#define MAIN_H

#include "stm32f1xx_hal.h"

#define LED_PIN              GPIO_PIN_13
#define LED_GPIO_PORT        GPIOC
#define LED_GPIO_CLK_ENABLE() __HAL_RCC_GPIOC_CLK_ENABLE()

/* STM32F103C8：64 KB Flash，最后一页（1 KB）用于参数区 */
#define PARAM_ADDR           0x0800FC00UL
#define PARAM_MAGIC          0x50415241UL /* "PARA" */
#define PARAM_VERSION        1U
#define PARAM_DEFAULT_VALUE  1000UL

void Error_Handler(void);

#endif /* MAIN_H */

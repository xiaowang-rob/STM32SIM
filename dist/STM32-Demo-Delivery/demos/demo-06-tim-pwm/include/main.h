#ifndef MAIN_H
#define MAIN_H

#include "stm32f1xx_hal.h"

#define LED_PIN              GPIO_PIN_13
#define LED_GPIO_PORT        GPIOC
#define LED_GPIO_CLK_ENABLE() __HAL_RCC_GPIOC_CLK_ENABLE()

/* TIM2 1 kHz 心跳观测脚：PA1 推挽输出 */
#define HEARTBEAT_PIN        GPIO_PIN_1
#define HEARTBEAT_PORT       GPIOA

/* TIM3_CH1 PWM 输出：PA6 */
#define PWM_PIN              GPIO_PIN_6
#define PWM_PORT             GPIOA

void Error_Handler(void);

#endif /* MAIN_H */

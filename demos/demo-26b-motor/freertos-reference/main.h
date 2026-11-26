#ifndef MAIN_H
#define MAIN_H

#include "stm32f1xx_hal.h"

#define LED_PIN              GPIO_PIN_13
#define LED_GPIO_PORT        GPIOC
#define LED_GPIO_CLK_ENABLE() __HAL_RCC_GPIOC_CLK_ENABLE()

/* 步进电机线圈：PA4 A+ / PA5 A- / PA6 B+ / PA7 B- */
#define MOTOR_PORT           GPIOA
#define MOTOR_PINS           (GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7)

#define MAX_SPEED            2000U   /* steps/s */
#define ACCEL                2000U   /* steps/s^2 */
#define ACCEL_STEP           (ACCEL / 100U) /* 每 10 ms 的速度增量 */
#define STEP_TICK_HZ         2000U          /* TIM3 步进节拍频率 */

void Error_Handler(void);

#endif /* MAIN_H */

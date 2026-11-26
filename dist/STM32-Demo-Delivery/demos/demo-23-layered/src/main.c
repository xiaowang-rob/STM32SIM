#include "main.h"

#include "app_protocol.h"
#include "app_sensor.h"
#include "bsp_i2c.h"
#include "bsp_uart.h"

#include <stdio.h>

static void SystemClock_Config(void);

int main(void)
{
    HAL_Init();
    SystemClock_Config();

    bsp_uart_init();
    bsp_i2c_init();
    app_protocol_init();

    int sensor_ok = app_sensor_init();
    printf("\r\n[demo-23] layered: main -> app -> bsp -> HAL\r\n");
    printf("[demo-23] sensor=%s, protocol=50 Hz\r\n", sensor_ok ? "OK" : "FAIL");

    while (1)
    {
        app_protocol_poll();
        app_sensor_poll();
    }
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

#include "app_sensor.h"

#include "bsp_i2c.h"
#include "stm32f1xx_hal.h"

#include <stdio.h>

static uint8_t s_ok = 0;
static uint8_t s_fail_count = 0;
static uint32_t s_errors = 0;
static uint32_t s_last_read = 0;
static uint32_t s_last_retry = 0;
static uint32_t s_print_div = 0;

static int16_t be16(const uint8_t *p)
{
    return (int16_t)(((uint16_t)p[0] << 8) | p[1]);
}

int app_sensor_init(void)
{
    uint8_t who = 0;
    if (bsp_i2c_read_reg(APP_SENSOR_ADDR, 0x75, &who, 1) != 0 || who != 0x68U)
    {
        bsp_i2c_recover();
        return 0;
    }

    if (bsp_i2c_write_reg(APP_SENSOR_ADDR, 0x6B, 0x00) != 0) return 0; /* wake */
    if (bsp_i2c_write_reg(APP_SENSOR_ADDR, 0x19, 9) != 0) return 0;    /* 100 Hz */
    if (bsp_i2c_write_reg(APP_SENSOR_ADDR, 0x1A, 0x03) != 0) return 0; /* DLPF */
    if (bsp_i2c_write_reg(APP_SENSOR_ADDR, 0x1B, 0x00) != 0) return 0; /* ±250 °/s */
    if (bsp_i2c_write_reg(APP_SENSOR_ADDR, 0x1C, 0x00) != 0) return 0; /* ±2 g */

    s_ok = 1;
    s_fail_count = 0;
    return 1;
}

void app_sensor_poll(void)
{
    uint32_t now = HAL_GetTick();

    if (!s_ok)
    {
        if ((uint32_t)(now - s_last_retry) >= 1000U)
        {
            s_last_retry = now;
            if (app_sensor_init())
            {
                printf("[demo-23] sensor recovered\r\n");
            }
        }
        return;
    }

    if ((uint32_t)(now - s_last_read) < 10U)
    {
        return;
    }
    s_last_read = now;

    uint8_t raw[14];
    if (bsp_i2c_read_reg(APP_SENSOR_ADDR, 0x3B, raw, sizeof(raw)) != 0)
    {
        s_errors++;
        bsp_i2c_recover();
        if (++s_fail_count >= 3U)
        {
            s_ok = 0;
            printf("[demo-23] sensor lost, errors=%lu\r\n", (unsigned long)s_errors);
        }
        return;
    }

    s_fail_count = 0;

    if (++s_print_div >= 10U)
    {
        s_print_div = 0;
        int16_t ax = be16(&raw[0]);
        int16_t ay = be16(&raw[2]);
        int16_t az = be16(&raw[4]);
        printf("[demo-23] sensor ax=%dmg ay=%dmg az=%dmg\r\n",
               (int)((int32_t)ax * 1000 / 16384),
               (int)((int32_t)ay * 1000 / 16384),
               (int)((int32_t)az * 1000 / 16384));
    }
}

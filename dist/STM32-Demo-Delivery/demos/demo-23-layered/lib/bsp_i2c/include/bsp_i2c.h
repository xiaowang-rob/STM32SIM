#ifndef BSP_I2C_H
#define BSP_I2C_H

#include <stdint.h>

/* I2C1：PB6 SCL / PB7 SDA，100 kHz，7 位地址（HAL 格式，已左移） */
void bsp_i2c_init(void);
int bsp_i2c_write_reg(uint8_t dev_addr, uint8_t reg, uint8_t value);
int bsp_i2c_read_reg(uint8_t dev_addr, uint8_t reg, uint8_t *buf, uint16_t len);
void bsp_i2c_recover(void);

#endif /* BSP_I2C_H */

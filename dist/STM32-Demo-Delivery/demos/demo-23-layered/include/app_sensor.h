#ifndef APP_SENSOR_H
#define APP_SENSOR_H

#include <stdint.h>

#define APP_SENSOR_ADDR 0xD0U

int app_sensor_init(void);
void app_sensor_poll(void);

#endif /* APP_SENSOR_H */

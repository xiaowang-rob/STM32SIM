#ifndef APP_PROTOCOL_H
#define APP_PROTOCOL_H

#include <stdint.h>

#define APP_PROTOCOL_RATE_HZ 50U

void app_protocol_init(void);
void app_protocol_poll(void);

#endif /* APP_PROTOCOL_H */

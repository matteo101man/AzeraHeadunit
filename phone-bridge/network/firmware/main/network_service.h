#ifndef AZERA_NETWORK_SERVICE_H
#define AZERA_NETWORK_SERVICE_H
#include <stdbool.h>
#include <stdint.h>
bool au_service_init(void);
void au_service_status(uint8_t*);
bool au_service_command(const uint8_t*,unsigned);
bool au_service_put(const uint8_t*,unsigned);
bool au_service_peek(uint8_t*);
void au_service_disconnect(void);
#endif

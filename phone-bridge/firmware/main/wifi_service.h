#ifndef AZERA_WIFI_SERVICE_H
#define AZERA_WIFI_SERVICE_H
#include <stdbool.h>
#include <stdint.h>
bool aw_service_init(void);
bool aw_service_submit(const uint8_t *data,unsigned length);
void aw_service_status(uint8_t *out);
bool aw_service_ap(unsigned index,uint8_t *out);
#endif

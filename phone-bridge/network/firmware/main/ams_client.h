#ifndef AZERA_AMS_CLIENT_H
#define AZERA_AMS_CLIENT_H
#include <stdbool.h>
#include <stdint.h>
/* Apple Media Service client on the bonded iPhone link (NimBLE host task). */
bool ams_client_init(void);
/* Copy the current now-playing mailbox (AN_BYTES); safe from the TinyUSB task. */
void ams_client_snapshot(uint8_t *out);
#endif

#ifndef AZERA_GATEWAY_H
#define AZERA_GATEWAY_H
#include <stdbool.h>
/* Plain HTTP/1.0 on the PPP address 10.77.0.1:8080 -> HTTPS cloud API.
   Contract and limits: cloud/API.md. Also starts SNTP once Wi-Fi is online. */
bool gateway_init(void);
#endif

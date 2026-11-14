#ifndef AZERA_NETWORK_SERVICE_API_H
#define AZERA_NETWORK_SERVICE_API_H
#include <stdint.h>
enum {AS_OFF=0,AS_WAIT_BRIDGE=1,AS_PREPARING=2,AS_DIALING=3,AS_ONLINE=4,AS_STOPPING=5,AS_FAILED=6,AS_CLOSED=7,AS_MISSING=8};
typedef struct {uint32_t size,state,error,ras_state,epoch,bridge_error,heartbeat;uint8_t ipv4[4];} ASStatus;
_Static_assert(sizeof(ASStatus)==32,"network status ABI");
#endif

#ifndef AZERA_WIFI_MAILBOX_H
#define AZERA_WIFI_MAILBOX_H
#include "../shared/wifi_control.h"
#define AW_MAIL_MAGIC 0x314d5741u
#define AW_MAIL_NAME W("AzeraBridgeLab.Wifi.v1")
/* Shares AB_LOCK_NAME's mutex. Never changes the original BLE mailbox ABI.
   pending: 0 idle, 1 UI queued, 2 driver owns the immutable command.
   A new USB attachment clears this mapping and increments generation. */
enum {AW_LINK_OFFLINE=0,AW_LINK_PROBING=1,AW_LINK_READY=2,AW_LINK_UNSUPPORTED=3,AW_LINK_FAULT=4};
enum {AW_RESULT_NONE=0,AW_RESULT_ACCEPTED=1,AW_RESULT_REJECTED=2,AW_RESULT_INVALID=3};
typedef struct {
    uint32_t magic,size,generation,link,error,heartbeat,pending,result,command_id,ap_count,ap_generation;
    uint8_t status[AW_STATUS_BYTES],aps[AW_MAX_AP][AW_AP_BYTES],command[AW_COMMAND_BYTES];
} AWMailbox;
#endif

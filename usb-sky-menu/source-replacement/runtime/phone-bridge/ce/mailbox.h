#ifndef AZERA_MAILBOX_H
#define AZERA_MAILBOX_H
#include "../shared/bridge_protocol.h"
#define AB_MAIL_MAGIC 0x31425a41u
#define AB_MAIL_NAME W("AzeraBridgeLab.Mail.v1")
#define AB_LOCK_NAME W("AzeraBridgeLab.Lock.v1")
/* One named mutex covers every field; no process-local pointers in mapping. */
typedef struct {
    uint32_t magic,size,generation,state,last_error,heartbeat,phone_epoch;
    ABQueue to_phone,from_phone;
} ABMailbox;
enum {AB_OFFLINE=0,AB_PROBING=1,AB_READY=2,AB_FAULT=3,AB_NO_PHONE=4};
#endif

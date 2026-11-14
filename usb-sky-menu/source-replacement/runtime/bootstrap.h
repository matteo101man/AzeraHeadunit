#ifndef GM_BOOTSTRAP_H
#define GM_BOOTSTRAP_H
#include "protocol.h"
/* This is the recovered initial UCom handshake, not complete hardware setup.
 * A retained MIM driver owns UART framing. No COM/UART access belongs here. */
enum { GM_BOOT_DETACHED,GM_BOOT_ALIVE_PENDING,GM_BOOT_WAITING,
       GM_BOOT_ACC_PENDING,GM_BOOT_HANDOFF,GM_BOOT_FAILED,GM_BOOT_UNKNOWN };
enum { GM_BOOT_SEND_ALIVE=1,GM_BOOT_SEND_ACC=2 };
typedef struct {
 GM_U32 phase,seen_ready,seen_acc,raw_acc,started_at,deadline_ms;
 GM_U32 pending,inflight,error,epoch;
} GM_BOOT;
void gm_boot_reset(GM_BOOT*);
int gm_boot_attach(GM_BOOT*,GM_U32,GM_U32);
int gm_boot_next(GM_BOOT*,GM_U8*,GM_U32*,GM_U32*);
int gm_boot_written(GM_BOOT*,GM_U32,GM_U32,int,GM_U32,GM_U32);
int gm_boot_receive(GM_BOOT*,const GM_U8*,GM_U32);
void gm_boot_tick(GM_BOOT*,GM_U32);
void gm_boot_detach(GM_BOOT*);
#endif

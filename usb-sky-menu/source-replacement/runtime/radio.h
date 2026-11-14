#ifndef GM_RADIO_H
#define GM_RADIO_H
#include "bootstrap.h"
#include "status-init.h"
enum {GM_RADIO_DETACHED,GM_RADIO_STARTING,GM_RADIO_OBSERVING,GM_RADIO_READY,GM_RADIO_UNKNOWN,GM_RADIO_REVOKED};
enum {GM_RADIO_BAND=1,GM_RADIO_TUNE,GM_RADIO_SEEK,GM_RADIO_STORE,GM_RADIO_RECALL};
/* Observed state is deliberately distinct from GM_CONFIRMED: no response IDs. */
#define GM_RADIO_OBSERVED 10u
typedef struct {
 GM_U32 phase,epoch,transport_epoch,boot_epoch,status_epoch,exclusive;
 GM_U32 stage,inflight,ticket,expected_bytes,written,started_at;
 GM_U32 authority_valid,authority_at,basic_valid,basic_at,preset_valid,preset_at;
 GM_U32 basic_query_at,preset_query_at,revision,band,frequency,presets[6];
 GM_U32 pending,operation,argument,pending_at,pending_revision,result,error;
 GM_U32 refresh,refreshes;
} GM_RADIO;
void gm_radio_reset(GM_RADIO*);
GM_U32 gm_radio_attach(GM_RADIO*,GM_U32);
/* Inputs must be the real worker-owned bootstrap/status states, live MIM epoch,
 * and exclusive local mode-coordinator grant, never globals fabricated by UI. */
GM_U32 gm_radio_begin(GM_RADIO*,const GM_BOOT*,const GM_STATUS_INIT*,GM_U32,int,GM_U32,GM_U32);
GM_U32 gm_radio_next(GM_RADIO*,GM_U8*,GM_U32*,GM_U32*);
GM_U32 gm_radio_written(GM_RADIO*,GM_U32,GM_U32,GM_U32,GM_U32,GM_U32,GM_U32);
GM_U32 gm_radio_receive(GM_RADIO*,const GM_U8*,GM_U32,GM_U32);
GM_U32 gm_radio_capable(const GM_RADIO*,GM_U32);
GM_U32 gm_radio_request(GM_RADIO*,GM_U32,int,GM_U32,GM_U8*,GM_U32*,GM_U32*);
void gm_radio_tick(GM_RADIO*,GM_U32);
/* Explicit local policy, not recovered OEM timing: while radio mode holds the
 * coordinator grant, re-query basic every 1000ms and presets every 2000ms. */
GM_U32 gm_radio_refresh(GM_RADIO*,GM_U32,GM_U8*,GM_U32*,GM_U32*);
void gm_radio_revoke(GM_RADIO*,GM_U32);
void gm_radio_end(GM_RADIO*,GM_U32);
void gm_radio_disconnect(GM_RADIO*);
#endif

/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_SERVICE_STATE_H
#define CP_SERVICE_STATE_H
#include "app-control.h"
#define CP_SERVICE_MAGIC 0x53505a41u
#define CP_SERVICE_TIMEOUT 3000u
/* Pointer-free private service bus. All access serialized by its CE gate.
 * No identities, pairing codes, callbacks or keys may be placed here.
 * Heartbeat belongs to the resident publisher; backend heartbeat to the
 * selected USB worker. A lost worker remains held until cooperative detach.
 * Session is a fresh service lifetime, not a USB connection generation. */
typedef struct {
 uint32_t magic,version,bytes,heartbeat,closing,ready;
 uint32_t backend_epoch,last_epoch,backend_heartbeat,backend_lost;
 CP_APP_CONTROL policy;
 uint32_t reserved[8];
} CP_SERVICE_STATE;
uint32_t cp_service_valid(const CP_SERVICE_STATE*);
uint32_t cp_service_begin(CP_SERVICE_STATE*,uint32_t session,uint32_t ready,uint32_t trusted,uint32_t now);
uint32_t cp_service_tick(CP_SERVICE_STATE*,uint32_t now);
/* Explicit validated backend readiness; never enable automatically on attach. */
uint32_t cp_service_ready(CP_SERVICE_STATE*,uint32_t ready,uint32_t trusted,uint32_t now);
uint32_t cp_service_attach(CP_SERVICE_STATE*,uint32_t session,uint32_t epoch,uint32_t now);
uint32_t cp_service_update(CP_SERVICE_STATE*,uint32_t session,uint32_t epoch,uint32_t state,uint32_t trusted,uint32_t error,uint32_t busy,uint32_t now);
uint32_t cp_service_enroll(CP_SERVICE_STATE*,uint32_t session,uint32_t epoch,uint32_t now);
/* Detach only AFTER protocol, backend callbacks and device handles retire.
 * Stale/lost workers can release their own lease, never a replacement lease. */
uint32_t cp_service_detach(CP_SERVICE_STATE*,uint32_t session,uint32_t epoch,uint32_t now);
uint32_t cp_service_stop(CP_SERVICE_STATE*,uint32_t now);
/* Publisher must withdraw/close its public mapping before final disposal. */
uint32_t cp_service_dispose(CP_SERVICE_STATE*);
#endif

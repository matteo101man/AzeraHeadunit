/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_CE_SERVICE_BUS_H
#define CP_CE_SERVICE_BUS_H
#include "service-state.h"
#define CP_SERVICE_MAP ((const uint16_t*)L"AzeraCarPlay.Service.State.v1")
#define CP_SERVICE_GATE ((const uint16_t*)L"AzeraCarPlay.Service.Gate.v1")
typedef struct {void*mapping;void*mutex;CP_SERVICE_STATE*shared;uint32_t session,owner,locked;} CP_CE_SERVICE_BUS;
/* One context per caller thread; contexts map the same pointer-free state.
 * Claim begins NOT READY. Owner validates its backend, opens the public app
 * publisher and then enables readiness under the private gate. No work that
 * can block on USB/crypto/disk is allowed under this gate. Public IPC may be
 * acquired while holding it; no caller may take these locks in reverse order.
 * All failures retain resources for close; abandoned gates fail closed. */
uint32_t cp_ce_service_claim(CP_CE_SERVICE_BUS*,uint32_t session,uint32_t now);
uint32_t cp_ce_service_join(CP_CE_SERVICE_BUS*,uint32_t now);
/* Every successful enter requires leave. Retry a failed leave before another
 * enter; never recursively acquire or transfer held mutex ownership. */
uint32_t cp_ce_service_enter(CP_CE_SERVICE_BUS*,uint32_t now);
uint32_t cp_ce_service_leave(CP_CE_SERVICE_BUS*);
/* Retired backend cleanup only. Checks gate/layout/session/epoch but allows a
 * stale publisher heartbeat, so a crashed service cannot trap a retired USB
 * lease forever. Never use this entry point to admit work or refresh state. */
uint32_t cp_ce_service_detach(CP_CE_SERVICE_BUS*,uint32_t epoch,uint32_t now);
/* Owner must withdraw public publisher and dispose shared state first.
 * A client closes only its own view/handles; it never erases shared state. */
uint32_t cp_ce_service_close(CP_CE_SERVICE_BUS*);
#endif

/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_CE_PAIR_STORE_H
#define CP_CE_PAIR_STORE_H
#include "pair-store.h"
typedef struct {void*file;uint32_t os_error,ready;uint16_t paths[2][240];} CP_CE_PAIR_STORE;
/* An existing private directory on persistent storage, exclusively owned by
 * the caller. No directory creation/erasure or search for alternate identities.
 * Do not use a removable/shared PC-exported directory in the real application.
 * Zeroed context; all calls serialized on its owning worker. A failed close
 * retains the handle and prevents further I/O until cleanup succeeds. */
uint32_t cp_ce_store_init(CP_CE_PAIR_STORE*,const uint16_t*directory);
uint32_t cp_ce_store_read(void*,uint32_t,uint8_t*,uint32_t,uint32_t*);
uint32_t cp_ce_store_write(void*,uint32_t,const uint8_t*,uint32_t);
uint32_t cp_ce_store_close(CP_CE_PAIR_STORE*);
/* CP_PAIR_RANDOM adapter to the original ROM's CeGenRandom export. Requests
 * require 1..CP_CRYPTO_MAX writable bytes; API failure wipes that destination.
 * No deterministic/time-based fallback.
 * API success alone does not establish hardware entropy quality. */
uint32_t cp_ce_pair_random(void*,uint8_t*,uint32_t);
#endif

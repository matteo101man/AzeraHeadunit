/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_CE_USBD_DETACH_H
#define CP_CE_USBD_DETACH_H
#include "ce-io.h"
/* Trusted CE USB_FUNCS only. Check before starting a worker. Matches this
 * firmware's API addresses, ClosePipe prefix and early-notify patch bytes.
 * Stock or unrecognized USBD is refused. This is a compatibility guard, not
 * authentication of arbitrary/untrusted code or pointers. */
int cp_ce_usbd_early(const CP_CE_FUNCS*);
/* ONLY inside that patched stack's USB_CLOSE_DEVICE callback, after stopping
 * new work, cp_ceio_quiesce and joining every worker using this context.
 * Retires a completed transfer and consumes pipes even when native ClosePipe
 * returns FALSE after actual retirement. No worker-side abort or payload copy.
 * RETAINED requires keeping all backing storage/module pins and forbids any
 * subsequent native calls after callback return. No reuse of unresolved state.
 * This does not register a driver or implement the enclosing module owner. */
uint32_t cp_ce_usbd_detach(CP_CE_IO*);
#endif

/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_SCREEN_TRANSFER_H
#define CP_SCREEN_TRANSFER_H
#include "screen-resource.h"
/* Explicit local UI action, not an ownership grant. Borrow/unborrow format
 * follows pinned LIVI video_playback::borrow_screen. Printable owner-supplied
 * ASCII borrow ID, 1..95 bytes, is copied synchronously into the event queue.
 * Borrow uses user-initiated priority/constraint 500. Caller retains its CSeq
 * and handles response/timeout through the existing event service. WAIT never
 * consumes a sequence. Neither queueing nor a 200 response changes resource
 * state: only a validated modesChanged notification does that. No auto retry,
 * takeover, default registration or physical screen/audio authority here. */
uint32_t cp_screen_transfer(CP_SCREEN_RESOURCE*,uint32_t borrow,const char*borrow_id,uint32_t now,uint32_t*sequence);
#endif

/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_PROJECTION_FOCUS_H
#define CP_PROJECTION_FOCUS_H
#include "projection-input-owner.h"
/* A reversible focus pause uses suspended=2; suspended=1 remains the existing
 * terminal input fault. Never resume a fault. Pause/resume run under the input
 * mutex. Release/step run outside it. Caller discards outstanding detached work
 * on pause and serializes all operations. Map counters/cancellation fences are
 * preserved, so an old contact cannot replay across focus restoration.
 * Resume waits until ordered all-up has entered the event service; caller also
 * requires a fresh usable video publication before invoking resume. */
uint32_t cp_projection_focus_pause(CP_PROJECTION_INPUT_OWNER*,CP_PROJECTION_INPUT_SHARED*,uint32_t now);
uint32_t cp_projection_focus_release(CP_PROJECTION_INPUT_OWNER*);
uint32_t cp_projection_focus_resume(CP_PROJECTION_INPUT_OWNER*,CP_PROJECTION_INPUT_SHARED*,uint32_t now);
#endif

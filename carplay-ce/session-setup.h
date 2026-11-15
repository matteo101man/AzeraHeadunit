/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_SESSION_SETUP_H
#define CP_SESSION_SETUP_H
#include "screen-setup.h"
#include "timing-ip6.h"
#include "event-ip6.h"
typedef uint64_t (*CP_SESSION_NTP)(void*user,uint32_t now);
typedef struct {
 CP_SCREEN_SETUP_CONFIG screen;CP_EVENT_IP6_CONFIG event;
 uint32_t timing_slot,timing_port;CP_SESSION_NTP ntp;void*clock_user;
} CP_SESSION_SETUP_CONFIG;
typedef struct {
 CP_CONTROL_CHANNEL*control;CP_SESSION_SETUP_CONFIG config;
 CP_SCREEN_SETUP screen;CP_TIMING_IP6 timing;CP_EVENT_IP6 event;
 const CP_CHANNEL_MEDIA*screen_ops;
 uint32_t epoch,generation,bound,closing,prepared,committed,used,next_token,token,kind,child_token,error;
 uint8_t fingerprint[64];
} CP_SESSION_SETUP;
/* Before any control input, replaces the screen-only backend with a composite
 * initial-session/screen router. Timing and events commit only after the full
 * encrypted SETUP reply is queued. Screen offers require initial commit.
 * Clock callback supplies fresh NTP time; no OS clock modification here.
 * Fixed ports/slots are explicit owner policy. Use distinct TCP slots and
 * event/screen listeners; the control listener remains separately owned.
 * No enabledFeatures until corresponding higher event/HID services exist.
 * Keep this context/ledgers and caller payload buffers through final cleanup.
 * Same serialized consumer/control rules as screen/event; no asynchronous
 * decoder may retain a view across stop. Full session teardown retires all
 * channels, stream-only teardown leaves timing/events. A verified shared secret
 * may reserve a session only once, including allocation failures/teardown.
 * Event plaintext/send uses c->event API; screen output uses c->screen API.
 * Initial timingProtocol is NTP only; low-power keepalive is not implemented. */
/* used retains the one-use reservation in bit 0 and committed RECORD in bit 1;
 * record state adds no context/IPC ABI bytes. Stream teardown retains RECORD,
 * while full teardown/stop withdraw it without resetting the one-use ledger. */
uint32_t cp_session_setup_bind(CP_SESSION_SETUP*,CP_CONTROL_CHANNEL*,uint32_t epoch,const CP_SESSION_SETUP_CONFIG*);
uint32_t cp_session_setup_step(CP_SESSION_SETUP*,uint32_t now);
/* RECORD completion is protocol state only, never a screen/audio grant. It is
 * false until the full authenticated reply has entered the transport queue,
 * and after full teardown, stop, stale generation or loss of pairing. */
uint32_t cp_session_setup_recorded(const CP_SESSION_SETUP*);
void cp_session_setup_stop(CP_SESSION_SETUP*);
#endif

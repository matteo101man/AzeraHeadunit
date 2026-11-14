/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_CE_OWNER_H
#define CP_CE_OWNER_H
#include "ce-usbd-detach.h"
enum{CP_OWNER_OK=0,CP_OWNER_INVALID=1,CP_OWNER_BUSY=2,CP_OWNER_IO=3,CP_OWNER_RETAINED=4};
enum{CP_OWNER_IDLE=0,CP_OWNER_ACTIVE=1,CP_OWNER_REMOVING=2,CP_OWNER_CLOSED=3,CP_OWNER_HELD=4};
enum{CP_OWNER_CHANNELS=4};
typedef struct CP_CE_OWNER CP_CE_OWNER;
typedef uint32_t(*CP_CE_OWNER_RUN)(CP_CE_OWNER*,void*);
typedef void(*CP_CE_OWNER_DONE)(CP_CE_OWNER*,void*);
struct CP_CE_OWNER{
 uint32_t magic;volatile int32_t initializing,stop,worker_done;
 uint32_t state,epoch,error,worker_result,notifications,joined,count;
 void*mutex;void*gate;void*worker;void*pin;void*device;void*cookie;
 CP_CE_IO*io[CP_OWNER_CHANNELS];CP_CE_FUNCS api;
 CP_CE_OWNER_RUN run;CP_CE_OWNER_DONE done;void*user;
};
/* Called inside USBDeviceAttach, while the caller owns native attach lifetime.
 * All channels must already be bound/opened to this device/epoch, without a
 * pending call. Zero-initialize the owner once; never memset live/held state.
 * Channel lifetime commits when this records epoch. INVALID/BUSY and failures
 * before that point leave channels with the caller; later failure cleanup is
 * owned here, and HELD state must never be reaped by the caller.
 * OK means the device must be accepted and its callback remains installed;
 * worker errors are separate. Only the patched/guarded USBD is supported.
 * A successful removal joins the worker, retires channels, closes per-device
 * kernel handles and releases its module pin while USBD still owns a reference.
 * The single mutex persists across reconnects (fixed cost per owner).
 * Reuse CLOSED only after the prior removal callback has returned, with a new
 * strictly increasing epoch (no wrap) and freshly rebound channels. HELD refuses reuse; backing storage and
 * module pins must survive until process shutdown, without stale USB API calls.
 * The worker must honor stopped()/IO cancellation, release borrowed protocol/
 * network state, and return. Never terminate it or let it free owner storage.
 * done runs under the owner lock in the removal callback; it must not reenter
 * owner operations, free owner/channels or issue USB calls. It may copy status.
 * Caller storage and any external user state outlive the complete callback. */
uint32_t cp_ce_owner_start(CP_CE_OWNER*,void*device,const CP_CE_FUNCS*,void*module,
 uint32_t epoch,CP_CE_IO*const*,uint32_t count,CP_CE_OWNER_RUN,CP_CE_OWNER_DONE,void*);
int cp_ce_owner_stopped(CP_CE_OWNER*);
/* Nonblocking soft stop. Does not unregister or release device lifetime; the
 * removal callback still owns final retirement. BUSY may be retried by caller.
 * A stale epoch cannot stop a reattached device. */
uint32_t cp_ce_owner_request_stop(CP_CE_OWNER*,uint32_t epoch);
/* Exclusive final disposal, after every callback/caller has returned, or in
 * DLL_PROCESS_DETACH after all loader references have gone. Refuses live/held
 * resources; releases the persistent mutex. Not a stop or forced shutdown. */
uint32_t cp_ce_owner_dispose(CP_CE_OWNER*);
#endif

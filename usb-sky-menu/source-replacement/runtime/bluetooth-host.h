#ifndef GM_BLUETOOTH_HOST_H
#define GM_BLUETOOTH_HOST_H
#include "protocol.h"
/* Pure, single-worker model. The CE adapter, not a remote sender, supplies
 * authenticated observations after checking exact image hashes, owned process
 * handles and GetWindowThreadProcessId. Window names alone are insufficient.
 * Only initial construction may call reset; never erase a live owner to restart.
 * Original UCom must never run: the standalone runtime remains the MIM owner;
 * the managed HGaPcom instance alone owns COM4. No OS calls occur here. */
#define GM_BT_AB_TAG 0x41425431u
#define GM_BT_DIAL_TAG 0x41425432u
#define GM_BT_AB_VALUE 0x40000000u
#define GM_BT_HOST_START_MS 8000u
#define GM_BT_HOST_REQUEST_MS 2000u
enum { GM_BT_HOST_OFF, GM_BT_HOST_STARTING, GM_BT_HOST_REGISTERED,
       GM_BT_HOST_USABLE, GM_BT_HOST_UNKNOWN, GM_BT_HOST_STOPPING,
       GM_BT_HOST_CLOSED };
enum { GM_BT_PCOM=1, GM_BT_NEO=2, GM_BT_BRIDGE=3 };
enum { GM_BT_PROCESS_LIVE=1, GM_BT_COM4_OPEN=2, GM_BT_SERIAL_READER=4,
       GM_BT_SERIAL_WRITER=8, GM_BT_GPIO_RESET=16, GM_BT_HOOKS_VERIFIED=32,
       GM_BT_CONTROLLER=64, GM_BT_COMMAND_QUEUE=128, GM_BT_MODULE_READY=256 };
#define GM_BT_HOST_EVIDENCE 511u
typedef struct {
 GM_U32 pcom_pid,neo_pid,pcom_thread,neo_thread;
 GM_U32 exact_images_verified,owned_processes,exclusive_com4;
 GM_U32 original_ucom_present,duplicate_service_present;
} GM_BT_HOST_LAUNCH;
typedef struct {
 GM_U32 magic,version,bytes,sequence,operation,argument;
 GM_U8 number[40];
} GM_BT_HOST_REQUEST;
typedef struct {
 GM_U32 phase,epoch,mim_epoch,started_at,evidence,result;
 GM_U32 pcom_pid,neo_pid,pcom_thread,neo_thread;
 GM_U32 pcom_window,neo_window,bridge_window;
 GM_U32 registration,request_sequence,pending,pending_at;
 GM_U32 last_response,revision;
 GM_BT_HOST_REQUEST request;
} GM_BT_HOST;
void gm_bt_host_reset(GM_BT_HOST *s);
GM_U32 gm_bt_host_begin(GM_BT_HOST *s,GM_U32 epoch,GM_U32 mim_epoch,
                       const GM_BT_HOST_LAUNCH *proof,GM_U32 now);
GM_U32 gm_bt_host_endpoint(GM_BT_HOST *s,GM_U32 epoch,GM_U32 role,
                          GM_U32 window,GM_U32 pid,GM_U32 thread);
/* copied data only; sender ownership is independently verified by CE adapter.
 * Allowed registration records: Neo->PCom 30 with Neo window tag;
 * PCom->Neo 30 31, Neo->PCom 30 32, PCom->standalone C9 with PCom tag.
 * The historical 30 32/31 discrepancy does NOT establish PCom state2. */
GM_U32 gm_bt_host_registration(GM_BT_HOST *s,GM_U32 epoch,GM_U32 role,
                              GM_U32 window,GM_U32 tag,const GM_U8 *data,GM_U32 bytes);
/* Latest verified dependency snapshot, replacing rather than accumulating bits.
 * MODULE_READY means actual original AB_STATE(0)==AB_VALUE|1, not an ACK.
 * Readiness concerns the reusable service; per-call/audio guards stay in ABH.
 * The trusted CE adapter rechecks process/endpoint ownership before dispatch,
 * replaces this observation on dependency changes and stops on MIM epoch loss.
 * These are local evidence inputs, never remotely writable IPC fields. No
 * heartbeat or OEM authority lease is invented by this module. */
GM_U32 gm_bt_host_observe(GM_BT_HOST *s,GM_U32 epoch,GM_U32 evidence);
GM_U32 gm_bt_host_usable(const GM_BT_HOST *s);
/* Validate/copy exact AB envelope for the single trusted standalone caller.
 * No embedded addresses, borrowed buffers, or generic legacy forwarding.
 * ACCEPTED means queued locally, never device/action confirmation. */
GM_U32 gm_bt_host_request(GM_BT_HOST *s,GM_U32 epoch,GM_U32 mim_epoch,
                         GM_U32 tag,const GM_U8 *data,GM_U32 bytes,GM_U32 now);
GM_U32 gm_bt_host_response(GM_BT_HOST *s,GM_U32 epoch,GM_U32 window,
                          GM_U32 sequence,GM_U32 response);
void gm_bt_host_tick(GM_BT_HOST *s,GM_U32 now);
void gm_bt_host_stop(GM_BT_HOST *s);
/* Actual process termination + all worker joins + handles closed are required
 * before this transition. Timeout never permits replacement service spawn. */
GM_U32 gm_bt_host_drained(GM_BT_HOST *s,GM_U32 processes_gone,
                         GM_U32 workers_joined,GM_U32 handles_closed);
#endif

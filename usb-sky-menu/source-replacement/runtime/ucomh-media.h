#ifndef GM_UCOMH_MEDIA_H
#define GM_UCOMH_MEDIA_H
#include "protocol.h"
#include "bootstrap.h"
#include "status-init.h"
/* Media endpoint toward the ORIGINAL UComH_New.exe (G Market in HGaMedia's
 * PATH_Av seat). UComH keeps MIM1:; this module never touches the driver.
 *
 * Recovered contract (UCOMH-MEDIA-NOTES.md):
 *  - Registration: HGAMedia 0x21C2C sends WM_COPYDATA to FindWindowW("UComH",0)
 *    with dwData = Media window, one byte 70, wParam 0. UComH 0x17D70 then maps
 *    the source devices 71/81/82/AD/A9/A5/C0-C2/B1/A2/B8-BA/32/91-93/98-9C/39/42
 *    to that window.
 *  - In CStateStandBy, 0x18A1C -> initOfAvApp 0x17648 sends Media E0 02 31 11
 *    (window config only), E0 01 12, the saved E0 05 14/15 power event, then
 *    writes E0 01 85, D0 01 49, E0 01 0A to the MCU itself.
 *  - Application packets: LibComm 0x101008 framing [device, n+1, function,
 *    payload...], COPYDATASTRUCT dwData 0, wParam 0. UComH 0x21C0C forwards
 *    them to the MCU (E0 04/05 through 0x1CCD0, E0 0B through 0x1F9E8).
 *  - Replies owned by Media (LibSystem): E0 12 -> E0 02 02 70 (0x1015F4),
 *    E0 03 -> E0 02 03 70 (0x10328C), E0 1B <mode> -> display-change ACK
 *    E0 06 0B <mode> 01 18 01 00 (0x101974 MAIN branch), forwarded by UComH
 *    0x1F9E8/0x1FA24. ModeStart/ModeEnd/ACC/power ACKs stay in mode.c.
 * Registration and replies are submissions only: UComH's SendMessage return
 * is not MCU completion and no reply carries a transaction ID. */
#define GM_UM_MEDIA_ID 0x70u
#define GM_UM_QUEUE 8u
enum { GM_UM_DETACHED,GM_UM_REGISTERING,GM_UM_REGISTERED,GM_UM_READY,GM_UM_FAILED,GM_UM_UNKNOWN };
enum { GM_UM_INPUT_PACKET=1,GM_UM_INPUT_INTRODUCTION=2 };
/* Why the endpoint became ready: ACC-on from initOfAvApp, or a power event
 * after a Run-state re-registration (0x18EBC sends no init replay). */
enum { GM_UM_READY_ACC=1,GM_UM_READY_POWER=2,GM_UM_READY_RUN=3 };
#define GM_UM_RUN_GRACE_MS 1500u   /* registered, no init replay for this long: UComH was already running (see gm_um_tick) */
typedef struct {GM_U32 kind,tag,bytes;GM_U8 data[GM_MAX_PACKET];} GM_UM_INPUT;
typedef struct {
 GM_U32 phase,epoch,peer,self,error,ready_reason,attached_at,registered_at,registration_sent;
 GM_U32 acc_on,acc_off,readiness_queries,power_on,power_off,received,ignored;
 GM_U8 power_on_bytes[4],power_off_bytes[4];
 GM_U32 window_flag,window_valid,display_mode,display_valid,display_changes,display_acks;
 GM_U32 sound_enabled,sound_valid,car_info_valid,navigation_ready,navigation_window,bt_pending;
 GM_U32 head,count,dropped;
 GM_U8 out[GM_UM_QUEUE][8];GM_U32 out_n[GM_UM_QUEUE];
 /* E0/95 car info, first payload byte bit 2 = reverse gear (LibSystem 0x101c9c). */
 GM_U32 reverse,reverse_valid,reverse_changes;
 /* Climate (DATC, device 0x31), decoded as factory LibDATC.dll does
  * (analysis/datc-api-notes.md): 0x92 main state, 0x93 temperatures, 0x9A
  * full status (silent). Temperatures in tenths of the current unit, 0xFFFF
  * = "--". datc_osd counts the car's own "show the climate popup" requests
  * (0x92 p[6] bit 3); datc_seq counts every accepted climate update. */
 GM_U32 datc_valid,datc_fahrenheit,datc_ac,datc_auto,datc_mode,datc_blower,datc_off;
 GM_U32 datc_dr_c,datc_dr_f,datc_ps_c,datc_ps_f,datc_out_c,datc_out_f,datc_osd,datc_seq;
 /* Physical hardkeys in USB mode (LibUSB.dll 0x110634 / 0x10bd90 / 0x1102bc):
  *   dev 0xAD, fun 0x52, p[3]==1 -> SEEK/TRACK UP (next)
  *   dev 0xAD, fun 0x52, p[3]==0 -> SEEK/TRACK DOWN (prev)
  *   dev 0xAD, fun 0x58          -> RANDOM/RDM key
  *   dev 0xAD, fun 0x55          -> CAT/FOLDER rocker buttons under SEEK
  *   dev 0xAD, fun 0x50          -> TUNE/FILE rotary knob turn & push
  * Monotonic counters consumed by the UI thread. */
 GM_U32 usb_seek_next,usb_seek_prev,usb_random_key;
} GM_UCOMH_MEDIA;
#define GM_UM_DATC 0x31u
void gm_um_reset(GM_UCOMH_MEDIA*);
/* LibComm 0x101008: packet = device, payload+1, function, payload. */
GM_U32 gm_um_frame(GM_U8*out,GM_U32 capacity,GM_U32 device,GM_U32 function,const GM_U8*payload,GM_U32 count,GM_U32*bytes);
/* Bounded copy of one inbound COPYDATA. Packets need dwData 0 and an exact
 * outer length; the only one-byte form is UComH 0x179F0's 60 introduction. */
GM_U32 gm_um_admit(GM_UM_INPUT*,GM_U32 tag,GM_U32 bytes,const void*data);
GM_U32 gm_um_attach(GM_UCOMH_MEDIA*,GM_U32 peer,GM_U32 self,GM_U32 now);
/* COPYDATA for the registration: dwData = own window, one byte 70. */
GM_U32 gm_um_registration(const GM_UCOMH_MEDIA*,GM_U32*tag,GM_U8*byte);
/* delivered: SendMessage reached UComH's window procedure. A timed-out or
 * failed send is UNKNOWN: UComH may already have stored the window. */
GM_U32 gm_um_registered(GM_UCOMH_MEDIA*,GM_U32 epoch,int delivered,GM_U32 error,GM_U32 now);
GM_U32 gm_um_introduction(GM_UCOMH_MEDIA*,const GM_UM_INPUT*);
/* One complete application packet from UComH. Queues Media's own replies. */
GM_U32 gm_um_receive(GM_UCOMH_MEDIA*,const GM_U8*,GM_U32,GM_U32 now);
int gm_um_next(GM_UCOMH_MEDIA*,GM_U8*,GM_U32*);
int gm_um_ready(const GM_UCOMH_MEDIA*);
/* Call regularly: promotes a late (Run-state) registration to READY. */
void gm_um_tick(GM_UCOMH_MEDIA*,GM_U32 now);
/* Express UComH-owned startup through the existing gates. READY means UComH
 * completed its own ALIVE/ACC handshake and initOfAvApp (which submits the
 * three media-ready queries); otherwise both gates are detached. Epochs only
 * change when the endpoint attaches again, so stale completions stay stale. */
void gm_um_gates(const GM_UCOMH_MEDIA*,GM_BOOT*,GM_STATUS_INIT*);
void gm_um_detach(GM_UCOMH_MEDIA*);
#endif

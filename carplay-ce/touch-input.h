/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_TOUCH_INPUT_H
#define CP_TOUCH_INPUT_H
#include "event-service.h"
#include "hid-touch.h"
#define CP_TOUCH_QUEUE 16u
enum {CP_TOUCH_DOWN=1,CP_TOUCH_MOVE,CP_TOUCH_UP,CP_TOUCH_CANCEL};
typedef struct {int32_t left,top;uint32_t width,height,x_max,y_max;} CP_TOUCH_VIEWPORT;
typedef struct {uint8_t report[12];uint32_t move;} CP_TOUCH_SAMPLE;
typedef struct {
 CP_EVENT_SERVICE*service;CP_TOUCH_VIEWPORT viewport;CP_TOUCH_SAMPLE queue[CP_TOUCH_QUEUE];
 uint32_t epoch,generation,active,down,x,y,head,count,cancel_pending;
 uint32_t captured,coalesced,overflows,submitted,next_sequence,error;
} CP_TOUCH_INPUT;
/* Serialized CE input owner. Initially zeroed; service outlives stop. Begin only
 * after an accepted paired event service and explicit matching HID/display
 * advertisement by its owner. Viewport excludes letterbox bars. Pixel maxima
 * are 1..32767; viewport extents 2..32767 and origins -32768..32767.
 * Pointer-down outside viewport is ignored; held gestures clamp at its edges.
 * Adjacent drag reports coalesce. Overflow discards unsent samples and queues
 * all-up, returns LIMIT and blocks new gestures until that release is submitted.
 * Cancel/focus loss does the same release. Stop wipes input without stopping
 * the service; graceful owners cancel and drain before stop. On disconnect the
 * paired session ends, so input is wiped rather than replayed on reconnect.
 * step submits at most one command. Call service_step separately for transport.
 * CE adapter recognizes pen messages, CANCELMODE, KILLFOCUS, CAPTURECHANGED.
 * Actual application WndProc/capability wiring is deliberately owner-controlled. */
uint32_t cp_touch_input_begin(CP_TOUCH_INPUT*,CP_EVENT_SERVICE*,const CP_TOUCH_VIEWPORT*);
uint32_t cp_touch_input_pointer(CP_TOUCH_INPUT*,uint32_t kind,int32_t x,int32_t y);
uint32_t cp_touch_input_ce_message(CP_TOUCH_INPUT*,uint32_t message,uint32_t wparam,uint32_t lparam);
uint32_t cp_touch_input_step(CP_TOUCH_INPUT*,uint32_t now);
void cp_touch_input_stop(CP_TOUCH_INPUT*);
#endif

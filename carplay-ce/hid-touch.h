/* SPDX-License-Identifier: GPL-3.0-or-later
 * Descriptor/report layout from LIVI hid.rs by Lasse Heitgres. */
#ifndef CP_HID_TOUCH_H
#define CP_HID_TOUCH_H
#include "bplist.h"
#define CP_HID_TOUCH_UUID 0x2a2a2a2au
#define CP_HID_TOUCH_DESCRIPTOR_BYTES 109u
#define CP_HID_TOUCH_REPORT_BYTES 12u
typedef struct {uint32_t x,y,down;} CP_HID_CONTACT;
/* Explicit pixel maxima, 1..32767 (signed HID logical maximum). Two slots in
 * the descriptor, but a CE pen supplies only one. No capability is advertised
 * automatically. Device output needs an explicitly configured display UUID. */
uint32_t cp_hid_touch_descriptor(uint8_t out[109],uint32_t x_max,uint32_t y_max);
uint32_t cp_hid_touch_report(uint8_t out[12],const CP_HID_CONTACT*,uint32_t count);
uint32_t cp_hid_touch_device(CP_BP_BUILD*,uint32_t x_max,uint32_t y_max,const char*display_uuid);
#endif

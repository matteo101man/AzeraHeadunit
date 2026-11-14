/* SPDX-License-Identifier: GPL-3.0-or-later
 * Field names based on LIVI info.rs by Lasse Heitgres. */
#ifndef CP_RECEIVER_INFO_H
#define CP_RECEIVER_INFO_H
#include "bplist.h"
typedef struct{
 char name[96],model[96],manufacturer[96],device_id[96],source_version[64];
 uint32_t night,right_hand_drive;
} CP_RECEIVER_INFO;
/* Current control-only runtime profile. No video/audio/HID backends are
 * registered yet: features=0, displays/hidDevices/bluetoothIDs empty, no audio
 * formats or codec claims. Explicit caller identity, never a guessed radio MAC.
 * Owned binary-plist output; config need only outlive synchronous encode. */
uint32_t cp_receiver_info(CP_BP_BUILD*,const CP_RECEIVER_INFO*);
#endif

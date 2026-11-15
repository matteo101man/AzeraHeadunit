/* SPDX-License-Identifier: GPL-3.0-or-later
 * Field names from pinned LIVI info.rs / hid.rs by Lasse Heitgres. */
#ifndef CP_PROJECTION_INFO_H
#define CP_PROJECTION_INFO_H
#include "receiver-info.h"
#include "hid-touch.h"
enum {CP_PROFILE_DISPLAY=1,CP_PROFILE_TOUCH=2,CP_PROFILE_SCREEN_POLICY=4};
enum {CP_PROFILE_VIDEO_BACKEND=1,CP_PROFILE_EVENT_BACKEND=2,CP_PROFILE_TIMING_BACKEND=4,CP_PROFILE_INPUT_BACKEND=8};
typedef struct {
 uint32_t enabled,backends,width,height,width_mm,height_mm,max_fps;
 char display_uuid[37];
} CP_PROJECTION_INFO;
/* Explicit owner policy, not hardware detection or proof of backend readiness.
 * Zero/null profile retains the existing control-only advertisement. Display
 * requires video/events/timing; touch additionally requires the input backend.
 * Coded size <=800x480, matching HID maxima. Physical dimensions and frame rate
 * must come from the caller's actual hardware policy; no inferred dimensions.
 * One main screen, one optional pen device. No audio/HEVC/rotation/knob/cluster,
 * Bluetooth, low-power keepalive, OEM resources or unsupported feature claims.
 * Explicit SCREEN_POLICY adds /info modes.resources with main-screen Take,
 * nice-to-have priority and anytime constraints (100). No audio/app-state
 * claims, local ownership grant or automatic policy for the default profile.
 * Owned synchronous plist; no config pointers survive encode. This does not
 * install the profile into a control connection or enable USB registration. */
uint32_t cp_projection_info(CP_BP_BUILD*,const CP_RECEIVER_INFO*,const CP_PROJECTION_INFO*);
#endif

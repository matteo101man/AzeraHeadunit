/* SPDX-License-Identifier: GPL-3.0-or-later
 * Wire schema based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI).
 * Codec only: this does not authorize, establish or advertise a session. */
#ifndef CP_SESSION_WIRE_H
#define CP_SESSION_WIRE_H
#include "csm.h"
#define CP_SESSION_IPS 8u
typedef struct{uint32_t offset,bytes;} CP_SESSION_TEXT; /* UTF-8, excludes NUL; borrows frame */
typedef struct{uint32_t present,has_available,available;CP_SESSION_TEXT identifier;} CP_SESSION_AVAIL;
typedef struct{
 uint32_t id,present; /* start-session top-level parameter presence bits */
 CP_SESSION_AVAIL availability[2];
 uint32_t ip_count[2];CP_SESSION_TEXT ip[2][CP_SESSION_IPS];
 CP_SESSION_TEXT bluetooth_id,usb_id,ssid,passphrase,device_id,public_key,source_version,sdk_version,asset_id;
 uint32_t wireless_present,channel,security,port,mutual_authentication,asset_version;
} CP_SESSION_WIRE;
/* Strict known-field scalar/string widths and duplicate rejection. Unknown
 * parameters are ignored after structural validation, including nested groups.
 * Strings may be empty. No IP/port suitability or peer authentication implied.
 * On failure output is zero. Output must not overlap immutable input. */
uint32_t cp_session_decode(const uint8_t*,uint32_t,CP_SESSION_WIRE*);
/* Wired-only builders. Optional device id: NULL omits. Empty address list is
 * legal on the wire. Caller provides bounded NUL-terminated strings. These
 * builders do not modify the receiver's identification/capability profile. */
uint32_t cp_session_wired_availability(CP_CSM_BUILD*,uint32_t available,const char*usb_id,uint32_t capacity);
uint32_t cp_session_wired_start(CP_CSM_BUILD*,const char*const*addresses,uint32_t count,uint32_t address_capacity,uint32_t port,const char*device_id,uint32_t device_capacity);
#endif

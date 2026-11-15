/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_PROJECTION_CHANNEL_H
#define CP_PROJECTION_CHANNEL_H
#include "control-channel.h"
#include "projection-info.h"
/* Bind only to a fresh connection with a media backend already installed.
 * Profile is owner memory, immutable and alive through channel stop. Explicit
 * backend flags are policy supplied by that owner, not an authentication check.
 * Invalid policy leaves the connection's existing info provider unchanged. */
uint32_t cp_channel_projection_bind(CP_CONTROL_CHANNEL*,const CP_PROJECTION_INFO*);
#endif

/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_RTSP_UNPAIRED_H
#define CP_RTSP_UNPAIRED_H
#include "rtsp-ip6.h"
#include "receiver-info.h"
/* Explicit pre-pair dispatcher only. OPTIONS and empty-body GET/POST /info
 * work before pairing. Pairing/auth handlers return 500 until their actual
 * backends exist; session/media methods remain 470. Never grants pairing or
 * upgrades encryption. Do not use after a verified control-channel upgrade.
 * One owner, borrowed config/scratch outlive call; response owns copied body. */
uint32_t cp_rtsp_unpaired_step(CP_RTSP_IP6*,const CP_RECEIVER_INFO*,CP_BP_BUILD*,uint32_t now);
#endif

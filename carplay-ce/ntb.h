/* SPDX-FileCopyrightText: 2025-2026 Lasse Heitgres
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)
 * CE C port, bounds/ownership validation added 2026. See NOTICE and LICENSE. */
#ifndef AZERA_CARPLAY_NTB_H
#define AZERA_CARPLAY_NTB_H
#include <stdint.h>
#define CP_NTB_MAX_FRAMES 32u
#define CP_NTB_MAX_TABLES 16u
#define CP_NTB_MAX_BYTES 65536u
enum{CP_NTB_OK,CP_NTB_INVALID,CP_NTB_LIMIT,CP_NTB_CRC_UNSUPPORTED};
typedef struct{uint32_t count,sequence,block_bytes;uint32_t offset[CP_NTB_MAX_FRAMES],length[CP_NTB_MAX_FRAMES];} CP_NTB_VIEW;
const char*cp_ntb_legal_notice(void);
/* One complete NTB16. Optional single zero short-packet padding byte is allowed
 * only at a 512-byte boundary. CRC-mode NDPs are refused until negotiated and
 * implemented. Output is cleared on failure; no partial datagrams escape.
 * Offsets borrow input storage, which the owner must retain until consumed.
 * Input and view storage must be separate valid objects. No OS I/O/allocation. */
uint32_t cp_ntb_parse(const uint8_t*,uint32_t,CP_NTB_VIEW*);
/* Same single-frame wire layout/512-byte padding as the pinned Rust builder.
 * Output and frame spans must not overlap. Refusal leaves output untouched and
 * sets written=0. A caller advances the 16-bit NCM sequence, including wrap. */
uint32_t cp_ntb_build(const uint8_t*,uint32_t,uint32_t,uint8_t*,uint32_t,uint32_t*);
#endif

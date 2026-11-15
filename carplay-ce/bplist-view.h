/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_BPLIST_VIEW_H
#define CP_BPLIST_VIEW_H
#include "bplist.h"
#define CP_BPV_MISSING 1u
typedef struct {uint32_t offset,end,payload,count,type,unit,depth;uint64_t number;} CP_BPV_NODE;
typedef struct {const uint8_t*data;uint32_t bytes,objects,root,ref_width,table;CP_BPV_NODE nodes[CP_BP_OBJECTS];uint8_t colors[CP_BP_OBJECTS];} CP_BP_VIEW;
/* Borrow immutable input, disjoint from the context, through stop. All objects/references are checked,
 * including unused objects. Cycles, overlapping objects, duplicate dictionary
 * keys and malformed Unicode are rejected. No allocation; context is large and
 * must live outside a small CE stack. Same MAX/OBJECTS/DEPTH bounds as encoder.
 * Supports bool, uint64, real/date bits, data, ASCII/UTF16, array and dictionary.
 * Unlike upstream lossy decoding, invalid ASCII/UTF16 is rejected. */
uint32_t cp_bpv_open(CP_BP_VIEW*,const uint8_t*,uint32_t bytes);
void cp_bpv_stop(CP_BP_VIEW*);
uint32_t cp_bpv_item(const CP_BP_VIEW*,uint32_t object,uint32_t index,uint32_t*out);
uint32_t cp_bpv_find(const CP_BP_VIEW*,uint32_t object,const char*ascii_key,uint32_t*out);
uint32_t cp_bpv_ascii(const CP_BP_VIEW*,uint32_t object,uint8_t*out,uint32_t capacity,uint32_t*bytes);
uint32_t cp_bpv_uint(const CP_BP_VIEW*,uint32_t object,uint64_t*out);
#endif

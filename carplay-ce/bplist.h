/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI bplist.rs by Lasse Heitgres (https://github.com/f-io/LIVI). */
#ifndef CP_BPLIST_H
#define CP_BPLIST_H
#include <stdint.h>
#define CP_BP_MAX 65536u
#define CP_BP_OBJECTS 1024u
#define CP_BP_DEPTH 32u
enum{CP_BP_OK,CP_BP_INVALID=2,CP_BP_LIMIT=3};
enum{CP_BP_BOOL,CP_BP_UINT,CP_BP_REAL,CP_BP_STRING,CP_BP_DATA,CP_BP_ARRAY,CP_BP_DICT};
/* Strings are explicit-length UTF-8 (including embedded NUL). REAL uses raw
 * IEEE754 binary64 bits in number; no target floating-point runtime required.
 * ARRAY/DICT bytes is an element count; data points to VALUEs/ENTRYs.
 * STRING/DATA bytes is the payload byte count. Scalar bytes/data
 * must be zero. Caller owns this immutable tree through synchronous encode.
 * Pointers are trusted owner memory; this is not a parser for untrusted input. */
typedef struct{uint32_t type,bytes;uint64_t number;const void*data;} CP_BP_VALUE;
typedef struct{const uint8_t*key;uint32_t bytes;CP_BP_VALUE value;} CP_BP_ENTRY;
typedef struct{CP_BP_VALUE value;uint32_t first,refs,offset,units,ascii;} CP_BP_NODE;
typedef struct{
 uint32_t bytes,error,objects,refs;CP_BP_NODE nodes[CP_BP_OBJECTS];uint32_t references[CP_BP_OBJECTS];uint8_t data[CP_BP_MAX];
} CP_BP_BUILD;
/* Zeroed/retired builder, disjoint immutable tree/payloads. Stable reference
 * ordering and integer/string widths match LIVI; repeated values are not
 * deduplicated. Output is owned; temporary pointers erase on success/failure.
 * Cycles/depth, invalid UTF-8, object/ref/output limits fail with no output. */
uint32_t cp_bplist_encode(CP_BP_BUILD*,const CP_BP_VALUE*);
#endif

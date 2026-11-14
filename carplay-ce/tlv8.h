/* SPDX-License-Identifier: GPL-3.0-or-later
 * TLV8 wire semantics based on LIVI by Lasse Heitgres; see LICENSE/NOTICE. */
#ifndef CP_TLV8_H
#define CP_TLV8_H
#include <stdint.h>
enum {CP_TLV_OK,CP_TLV_INVALID,CP_TLV_LIMIT};
#define CP_TLV_CAP 8192u
#define CP_TLV_ITEMS 256u
typedef struct {uint32_t kind,bytes;const uint8_t*data;} CP_TLV_ITEM;
typedef struct {uint32_t offset,bytes,present;} CP_TLV_FIELD;
typedef struct {uint32_t bytes,error;CP_TLV_FIELD fields[256];uint8_t data[CP_TLV_CAP];} CP_TLV8;
/* Synchronous, single owner. Inputs must remain immutable during the call and
 * must not overlap output storage. Encode uses ordered items, inserting a
 * separator between adjacent items with the same kind. Decode keeps the last
 * logical value for each kind and joins consecutive 255-byte fragments.
 * Unlike the permissive reference decoder, truncated input is rejected.
 * Both operations copy all retained data; no input pointers survive the call.
 * Failure and clear erase all prior output. Decode/get borrows remain valid
 * only until the next encode/decode/clear on the same context. */
uint32_t cp_tlv8_encode(CP_TLV8*,const CP_TLV_ITEM*,uint32_t count);
uint32_t cp_tlv8_decode(CP_TLV8*,const uint8_t*,uint32_t bytes);
const uint8_t*cp_tlv8_get(const CP_TLV8*,uint32_t kind,uint32_t*bytes);
void cp_tlv8_clear(CP_TLV8*);
#endif

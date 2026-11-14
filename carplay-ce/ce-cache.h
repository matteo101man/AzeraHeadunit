/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_CE_CACHE_H
#define CP_CE_CACHE_H
#include <stdint.h>
enum{CP_CACHE_OK=0,CP_CACHE_INVALID=1,CP_CACHE_MISMATCH=2,CP_CACHE_MISSING=3};
typedef struct {uint32_t vid,pid,release,configuration,number,alt,klass,subclass,protocol,in_address,out_address;} CP_CE_MATCH;
typedef struct {uint32_t number,alt;uint8_t in[7],out[7];} CP_CE_BULK_PAIR;
/* Only for live trusted original-CE USB_DEVICE objects returned by GetDeviceInfo.
 * It bounds counts/strides and validates identity/configuration/interface and
 * copies raw endpoint descriptors. It is not a raw USB descriptor parser or a
 * validator for arbitrary user pointers. The device owner must hold native
 * object lifetime; alternate-setting activation is a separate USB operation.
 * Output is cleared on failure. Do not alias output with native objects. */
uint32_t cp_ce_cache_bulk(const void*,const CP_CE_MATCH*,CP_CE_BULK_PAIR*);
#endif

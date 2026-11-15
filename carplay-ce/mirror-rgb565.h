/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_MIRROR_RGB565_H
#define CP_MIRROR_RGB565_H
#include <stdint.h>
enum {CP_MIRROR_OK,CP_MIRROR_WAIT,CP_MIRROR_INVALID,CP_MIRROR_STALE,CP_MIRROR_CLOSED};
typedef struct {uint8_t*pixels;uint32_t capacity,epoch,active,used,width,height,ready,at,frames;uint64_t stamp,last_stamp;} CP_MIRROR_RGB565;
/* Serialized, caller-owned disjoint pixels (<=768000 bytes), initially zeroed.
 * Feed only authenticated/decrypted AZPC records. Kind 3 body is LE32 kind,w,h,
 * LE64 monotonic microseconds, LE32 byte offset, RGB565LE payload. No file I/O,
 * hidden allocation, input injection or network readiness. A complete frame is
 * borrowed until consume; no partial frame may be displayed. 10s expiry wipes
 * all owned pixels. A new timestamp with offset zero can abandon a partial.
 * Call stop on transport loss and before releasing the pixels.
 */
uint32_t cp_mirror_rgb565_begin(CP_MIRROR_RGB565*,uint32_t epoch,uint8_t*,uint32_t capacity);
uint32_t cp_mirror_rgb565_feed(CP_MIRROR_RGB565*,uint32_t epoch,const uint8_t*,uint32_t bytes,uint32_t now);
uint32_t cp_mirror_rgb565_consume(CP_MIRROR_RGB565*,uint32_t epoch,uint32_t now);
void cp_mirror_rgb565_stop(CP_MIRROR_RGB565*);
#endif

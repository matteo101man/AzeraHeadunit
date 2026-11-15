/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_YUV_RGB565_H
#define CP_YUV_RGB565_H
#include <stdint.h>
/* Even planar Y/U/V, tightly packed, <=800x480. Output is top-down little-endian
 * RGB565, tightly packed and 2-byte aligned. Disjoint buffers, no floating point.
 * Matrix 1=BT709, 5/6=BT601, unspecified 2 defaults to BT601 at this SD size.
 * Both full and studio range are explicit; unsupported matrices are rejected. */
uint32_t cp_yuv_rgb565(uint8_t*out,uint32_t capacity,const uint8_t*yuv,uint32_t bytes,uint32_t width,uint32_t height,uint32_t full_range,uint32_t matrix);
#endif

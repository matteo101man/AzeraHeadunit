/* Force-included into every FFmpeg file built for Windows CE (see ce_build.py
 * --cflags "-include ce_compat.h"). Declares the CE-side helpers that musl's
 * headers don't provide; their definitions live in ce_libc_shim.c. */
#ifndef AZERA_CE_COMPAT_H
#define AZERA_CE_COMPAT_H
#ifndef __ASSEMBLER__ /* also force-included into the NEON .S files */
#include <stddef.h>
void *_aligned_malloc(size_t size, size_t alignment);
void *_aligned_realloc(void *ptr, size_t size, size_t alignment);
void _aligned_free(void *ptr);
#endif
#endif

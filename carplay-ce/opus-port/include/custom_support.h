#ifndef AZERA_OPUS_CUSTOM_SUPPORT_H
#define AZERA_OPUS_CUSTOM_SUPPORT_H
#include <stddef.h>
#define OVERRIDE_OPUS_ALLOC
#define OVERRIDE_OPUS_REALLOC
#define OVERRIDE_OPUS_FREE
extern unsigned cp_opus_alloc_attempts;
static inline void*opus_alloc(size_t n){(void)n;cp_opus_alloc_attempts++;return 0;}
static inline void*opus_realloc(void*p,size_t n){(void)p;(void)n;cp_opus_alloc_attempts++;return 0;}
static inline void opus_free(void*p){if(p)cp_opus_alloc_attempts++;}
#endif

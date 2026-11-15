#ifndef CP_H264_STDLIB_H
#define CP_H264_STDLIB_H
#include <stddef.h>
void*cp_h264_malloc(size_t);
void cp_h264_free(void*);
#define malloc cp_h264_malloc
#define free cp_h264_free
#endif

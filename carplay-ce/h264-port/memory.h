#ifndef CP_H264_MEMORY_H
#define CP_H264_MEMORY_H
#include <stddef.h>
void*cp_h264_memcpy(void*,const void*,size_t);
void*cp_h264_memset(void*,int,size_t);
#define memcpy cp_h264_memcpy
#define memset cp_h264_memset
#endif

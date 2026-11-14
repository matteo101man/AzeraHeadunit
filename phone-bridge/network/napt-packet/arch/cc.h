#ifndef AZERA_NAPT_HOST_CC_H
#define AZERA_NAPT_HOST_CC_H
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#define BYTE_ORDER LITTLE_ENDIAN
#define PACK_STRUCT_STRUCT __attribute__((packed))
#define PACK_STRUCT_BEGIN
#define PACK_STRUCT_END
#define PACK_STRUCT_FIELD(x) x
#endif

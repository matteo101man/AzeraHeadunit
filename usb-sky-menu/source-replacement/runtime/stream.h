#ifndef GM_STREAM_H
#define GM_STREAM_H
#include "protocol.h"
/* Application-byte assembly for retained MIM_Read. This is not a UART parser.
 * One owner feeds bytes in read order, and consumes a completed buffer before
 * the next byte. A bad length is terminal until explicit disconnect/reset. */
typedef struct {
 GM_U8 packet[GM_MAX_PACKET];
 GM_U32 used,needed,fault,completed;
} GM_STREAM;
void gm_stream_reset(GM_STREAM*);
int gm_stream_byte(GM_STREAM*,GM_U8);
#endif

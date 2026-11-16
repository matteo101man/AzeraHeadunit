#ifndef GM_CODEC_CLOCK_H
#define GM_CODEC_CLOCK_H
#include <stdint.h>
typedef struct {void*context;uint32_t(*image_width_export)(void*);int(*read)(void*,uint32_t,void*,uint32_t);} GM_CODEC_READER;
typedef struct {uint32_t valid,position_ms,duration_ms,paused;uint16_t path[260];} GM_CODEC_CLOCK;
/* Read-only observer of the exact original LibMMCodec, no DLL loading, calls
 * into OEM code, seeking or wave ownership. Caller must independently establish
 * that this decoder owns the selected music source. Bracketed reads reject
 * metadata/seek/teardown races. No extrapolation while unavailable or paused.
 */
int gm_codec_clock_read(const GM_CODEC_READER*,int selected_decoder,GM_CODEC_CLOCK*);
#endif

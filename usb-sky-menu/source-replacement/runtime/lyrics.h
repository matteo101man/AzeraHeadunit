#ifndef GM_LYRICS_H
#define GM_LYRICS_H
#include <stdint.h>
#define GM_LRC_BYTES 65536u
#define GM_LRC_LINES 512u
#define GM_LRC_UNITS 32768u
enum {GM_LRC_OK,GM_LRC_EMPTY,GM_LRC_INVALID,GM_LRC_LIMIT};
typedef struct {uint32_t ms;uint16_t start,length;} GM_LRC_LINE;
typedef struct {uint32_t count,units;int32_t offset;GM_LRC_LINE lines[GM_LRC_LINES];uint16_t text[GM_LRC_UNITS];} GM_LRC;
/* Bounded UTF-8 LRC, optional BOM/CRLF, repeated timestamp tags, millisecond
 * precision, stable timestamp order and [offset:]. Positive offset advances
 * lyrics. No allocation/I/O or microphone. Caller serializes load and reads.
 * Failure erases the old song. Empty timed text deliberately clears a line.
 * at() consumes a verified track playback position; never a wall-clock timer.
 * advance_ms is a user correction, positive earlier. Before first cue: UINT32_MAX.
 */
void gm_lrc_clear(GM_LRC*);
uint32_t gm_lrc_parse(GM_LRC*,const uint8_t*,uint32_t bytes);
uint32_t gm_lrc_at(const GM_LRC*,uint32_t position_ms,int32_t advance_ms);
const uint16_t*gm_lrc_text(const GM_LRC*,uint32_t index,uint32_t*units);
#endif

#ifndef GM_DIMMER_H
#define GM_DIMMER_H
#include "protocol.h"

/* Original LibVideo mode values. These are preferences, not hardware states. */
enum { GM_DIMMER_DAY=0, GM_DIMMER_AUTO=1, GM_DIMMER_NIGHT=2 };
enum { GM_DIMMER_TARGET=0, GM_DIMMER_INVALID, GM_DIMMER_DISCONNECTED,
       GM_DIMMER_UNKNOWN, GM_DIMMER_STALE };
#define GM_DIMMER_FRESH_MS 3000u

typedef struct {
 GM_U32 connected,known,illumination,observed_at,now;
} GM_DIMMER_OBSERVATION;
typedef struct {
 GM_U32 result,target_valid,raw_brightness,dimmed,age_ms;
} GM_DIMMER_TARGET_STATE;

/* Pure calculation: no write, hardware readiness, or confirmation authority.
 * AUTO needs a connected, known, fresh boolean observation. DAY/NIGHT do not
 * depend on Vehicle data. Any computed target still needs the caller's real
 * display worker submission/readback and connection checks.
 * All failures clear target_valid and raw_brightness (zero is not a target).
 */
GM_U32 gm_dimmer_evaluate(GM_U32 mode,GM_U32 logical_level,
 const GM_DIMMER_OBSERVATION *observation,GM_DIMMER_TARGET_STATE *out);
#endif

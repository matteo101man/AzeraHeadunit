#ifndef GM_BRIGHTNESS_SETTINGS_H
#define GM_BRIGHTNESS_SETTINGS_H
#include "protocol.h"
/* Registry preference only: no display driver or startup write is performed. */
typedef struct {
 GM_U32 value,draft,valid,draft_valid,dirty,result,error,close_error,wrote;
} GM_BRIGHTNESS_SETTINGS;
/* result: 0 neutral, 1 verified, 2 unavailable/failure before write,
 * 3 unverified after write (registry value may have changed). */
void gm_brightness_settings_reset(GM_BRIGHTNESS_SETTINGS*);
void gm_brightness_settings_load(GM_BRIGHTNESS_SETTINGS*);
void gm_brightness_settings_cancel(GM_BRIGHTNESS_SETTINGS*);
int gm_brightness_settings_choose(GM_BRIGHTNESS_SETTINGS*,GM_U32);
int gm_brightness_settings_save(GM_BRIGHTNESS_SETTINGS*,GM_U32 value);
#endif

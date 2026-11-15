/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CP_MEDIA_RESOURCES_H
#define CP_MEDIA_RESOURCES_H
#include "screen-resource.h"
#include "audio-resource.h"
typedef struct {CP_SCREEN_RESOURCE screen;CP_AUDIO_RESOURCE audio;} CP_MEDIA_RESOURCES;
/* One synchronous request handler for the same modesChanged dictionary.
 * Parse both into small staged copies, then commit all affected ownership
 * snapshots together. A bad screen entry cannot partially grant audio, and
 * a bad audio entry cannot partially grant the screen. Unrelated commands
 * remain 404 for the higher handler to route. No OS calls or device grants. */
uint32_t cp_media_resources_begin(CP_MEDIA_RESOURCES*,CP_EVENT_SERVICE*);
uint32_t cp_media_resources_request(CP_MEDIA_RESOURCES*,CP_BP_VIEW*,const uint8_t*,const CP_EVENT_MESSAGE_VIEW*);
void cp_media_resources_stop(CP_MEDIA_RESOURCES*);
#endif

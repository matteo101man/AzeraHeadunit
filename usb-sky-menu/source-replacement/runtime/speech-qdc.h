#ifndef GM_SPEECH_QDC_H
#define GM_SPEECH_QDC_H
#include "speech-session.h"
/* Serialized owner. Specific CNC phone-menu resource from factory QDC data.
 * Entry prompt, transition dispatch and controller integration are separate. */
GM_U32 gm_speech_qdc_phone_main(GM_SPEECH_SESSION*);
#endif

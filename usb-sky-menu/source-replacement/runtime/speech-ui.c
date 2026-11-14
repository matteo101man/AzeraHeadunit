/* UI-thread owner. No SDK construction or audio-route acquisition here. */
#include "speech-assets.c"
#include "speech-engine.c"
#include "speech-session.c"
#include "speech-result.c"
#include "speech-flow.c"
#include "speech-frame.c"
#include "speech-turn.c"
#include "speech-worker.c"
#include "speech-collection.c"
#include "speech-controller.c"
#include "speech-worker-ce.c"
static GM_SPEECH_CONTROLLER gm_ui_voice;
static GM_U32 gm_ui_voice_last=GM_UNAVAILABLE,gm_ui_voice_requests;
/* Bootstrap must supply fully prepared session/result and real audio/microphone
 * authority. The current standalone bootstrap never calls this binding. */
static GM_U32 gm_ui_voice_bind(GM_SPEECH_SESSION*s,GM_SPEECH_RESULT*r){GM_SPEECH_THREADS t;
 if(!gm_ui_snapshot.hardware_ready||!gm_ui_snapshot.initialization_ready)return GM_UNAVAILABLE;
 gm_speech_threads_ce(&t);return gm_speech_controller_bind(&gm_ui_voice,s,r,&t);
}
static GM_U32 gm_ui_voice_start(void){
 if(gm_ui_voice_requests!=0xffffffffu)gm_ui_voice_requests++;
 if(gm_ui_voice.phase==GM_VC_EMPTY)return gm_ui_voice_last=GM_UNAVAILABLE;
 if(gm_ui_voice.phase==GM_VC_LISTENING)return gm_ui_voice_last=gm_speech_controller_cancel(&gm_ui_voice);
 if(gm_ui_voice.phase==GM_VC_READY){GM_U32 e=gm_speech_controller_acknowledge(&gm_ui_voice);if(e!=GM_OK)return gm_ui_voice_last=e;}
 return gm_ui_voice_last=gm_speech_controller_start(&gm_ui_voice,GM_FLOW_MENU);
}
static GM_U32 gm_ui_voice_poll(void){
 if(gm_ui_voice.phase==GM_VC_EMPTY)return GM_UNAVAILABLE;
 return gm_ui_voice_last=gm_speech_controller_poll(&gm_ui_voice);
}
static GM_U32 gm_ui_voice_shutdown(void){
 if(gm_ui_voice.phase==GM_VC_EMPTY)return GM_OK;
 return gm_speech_controller_shutdown(&gm_ui_voice);
}
static int gm_ui_voice_drained(void){return gm_ui_voice.phase==GM_VC_EMPTY||gm_ui_voice.phase==GM_VC_QUIESCED;}

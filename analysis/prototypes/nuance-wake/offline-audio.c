/* Private bounded PCM adapter: no waveIn, recording, hardware or vehicle IPC.
 * Layout matches original SpeechPAK audio input callback table (36 bytes ARM32).
 */
typedef unsigned long U32;
typedef signed short S16;
typedef struct {
 const S16 *pcm; U32 count,position,held,started,opened;
} OfflinePCM;
int OfflineOpen(OfflinePCM *s,U32 rate) {
 if(!s||!s->pcm||!s->count||rate!=16000)return 1;
 s->position=0;s->held=0;s->started=0;s->opened=1;return 0;
}
int OfflineClose(OfflinePCM *s) {
 if(!s)return 1;s->opened=0;s->started=0;s->held=0;return 0;
}
int OfflineStart(OfflinePCM *s) {
 if(!s||!s->opened)return 1;s->started=1;s->position=0;s->held=0;return 0;
}
int OfflineGetFrame(OfflinePCM *s,const S16 **pcm,U32 *samples) {
 U32 n;if(!pcm||!samples)return 1;*pcm=0;*samples=0;
 if(!s||!s->opened||!s->started||s->position>=s->count)return 0;
 n=s->held?s->held:s->count-s->position;if(n>320)n=320;
 s->held=n;*pcm=s->pcm+s->position;*samples=n;return 0;
}
int OfflineReturnFrame(OfflinePCM *s,const S16 *pcm) {
 if(!s||!s->held||pcm!=s->pcm+s->position)return 1;
 s->position+=s->held;s->held=0;return 0;
}
int OfflineHasFrame(OfflinePCM *s) {
 return s&&s->opened&&s->started&&s->position<s->count;
}
int OfflineStop(OfflinePCM *s) {
 if(!s)return 1;s->started=0;s->held=0;return 0;
}
typedef struct {
 U32 size;OfflinePCM *context;
 int (*open)(OfflinePCM *,U32);int (*close)(OfflinePCM *);
 int (*start)(OfflinePCM *);int (*get)(OfflinePCM *,const S16 **,U32 *);
 int (*giveback)(OfflinePCM *,const S16 *);int (*has)(OfflinePCM *);
 int (*stop)(OfflinePCM *);
} InputCallbacks;
void OfflineCallbacks(InputCallbacks *out,OfflinePCM *s) {
 if(!out)return;out->size=sizeof(*out);out->context=s;
 out->open=OfflineOpen;out->close=OfflineClose;out->start=OfflineStart;
 out->get=OfflineGetFrame;out->giveback=OfflineReturnFrame;
 out->has=OfflineHasFrame;out->stop=OfflineStop;
}
/* At EOF HasFrame returns0 and GetFrame gives null/zero. Exact recognizer
 * handling of EOF remains unproven; a future runner must invoke DlgStop from
 * its own bounded timeout/cancellation path. No infinite engine loop implied.
 */

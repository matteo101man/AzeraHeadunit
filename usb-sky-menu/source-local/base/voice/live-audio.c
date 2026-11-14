/* One consumer of the Homebrew-owned PCM ring; never opens waveIn. */
typedef short S16;
typedef struct{const S16*pcm;U32 count,position,held,started,opened,dropped;S16 frame[320];} OfflinePCM;
static int voice_alive(void){return !private_cancel&&voice&&voice->active&&GetTickCount()-voice->heartbeat<3000;}
int OfflineOpen(OfflinePCM*s,U32 rate){if(!s||rate!=16000||!voice_alive())return 1;s->opened=1;s->started=s->held=0;return 0;}
int OfflineClose(OfflinePCM*s){if(!s)return 1;s->opened=s->started=s->held=0;return 0;}
int OfflineStart(OfflinePCM*s){if(!s||!s->opened||!voice_alive())return 1;s->started=1;s->held=0;s->dropped=voice->dropped;return 0;}
int OfflineGetFrame(OfflinePCM*s,const S16**pcm,U32*n){U32 w,r,i;if(!s||!pcm||!n)return 1;*pcm=0;*n=0;
 if(!s->opened||!s->started)return 1;
 if(!voice_alive()||!voice->capture||voice->dropped!=s->dropped)return 0;
 if(s->held){*pcm=s->frame;*n=s->held;return 0;}
 r=voice->read_index;w=voice->write_index;if(w-r>VOICE_CAPACITY)return 1;if(w-r<320)return 0;
 for(i=0;i<320;i++)s->frame[i]=voice->samples[(r+i)&(VOICE_CAPACITY-1)];s->held=320;*pcm=s->frame;*n=320;return 0;}
int OfflineReturnFrame(OfflinePCM*s,const S16*pcm){if(!s||!s->held||pcm!=s->frame)return 1;voice->read_index+=s->held;s->position+=s->held;s->held=0;return 0;}
int OfflineHasFrame(OfflinePCM*s){if(!s||!s->opened||!s->started)return 0;if(!voice_alive()||!voice->capture||voice->dropped!=s->dropped){Sleep(5);return 0;}
 if(voice->write_index-voice->read_index>=320)return 1;Sleep(5);return 0;}
int OfflineStop(OfflinePCM*s){if(!s)return 1;s->started=s->held=0;return 0;}
typedef struct{U32 size;OfflinePCM*context;int(*open)(OfflinePCM*,U32);int(*close)(OfflinePCM*);int(*start)(OfflinePCM*);int(*get)(OfflinePCM*,const S16**,U32*);int(*giveback)(OfflinePCM*,const S16*);int(*has)(OfflinePCM*);int(*stop)(OfflinePCM*);} InputCallbacks;
void OfflineCallbacks(InputCallbacks*out,OfflinePCM*s){out->size=sizeof(*out);out->context=s;out->open=OfflineOpen;out->close=OfflineClose;out->start=OfflineStart;out->get=OfflineGetFrame;out->giveback=OfflineReturnFrame;out->has=OfflineHasFrame;out->stop=OfflineStop;}

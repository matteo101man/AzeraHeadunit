#ifdef AZERA_STANDALONE
/* Standalone controller owns voice jobs; legacy listener is excluded. */
static void kk_command_reply(void);
static void voice_execute_command(U32 id){
 switch(id){case 1:controller_action(1);break;case 2:controller_action(0);break;case 3:controller_action(7);break;case 4:controller_action(6);break;case 5:controller_action(3);break;case 6:controller_action(2);break;default:return;}
 kk_command_reply();
}
static void voice_close(void){gm_ui_voice_shutdown();}
static void voice_open(void){logline(L("Standalone voice awaits audio/microphone authority and prepared engine."));}
static void voice_push(const short*pcm,U32 n){(void)pcm;(void)n;}
static void voice_poll(U32 now,int capture){(void)now;(void)capture;gm_ui_voice_poll();}
#else
/* Only open while Homebrew is open. Nuance stays in its own process. */
#include "voice-shared.h"
typedef H(*VOICECREATE)(H,void*,U32,U32,U32,const W*);
typedef void*(*VOICEMAP)(H,U32,U32,U32,U32);
typedef int(*VOICEUNMAP)(void*);
typedef U32(*VOICEWAIT)(H,U32);
static VOICECREATE voice_create_api;static VOICEMAP voice_map_api;static VOICEUNMAP voice_unmap_api;static VOICEWAIT voice_wait_api;
static H voice_mapping,voice_process;static VoiceShared*voice_shared;
static U32 voice_wakes,voice_stops,voice_last_state=0xffffffffu,voice_session_counter,voice_summary;
static void kk_wake_reply(int);
static void kk_command_reply(void);
static void voice_execute_command(U32 id){
 switch(id){case 1:controller_action(1);break;case 2:controller_action(0);break;case 3:controller_action(7);break;case 4:controller_action(6);break;
 case 5:bluetooth_poll();if(bluetooth_connected())bluetooth_next();else controller_action(3);break;
 case 6:bluetooth_poll();if(bluetooth_connected())bluetooth_previous();else controller_action(2);break;default:return;}
 if(voice_shared)voice_shared->armed_until=0;kk_command_reply();
}
static void voice_close(void){
 if(voice_shared){voice_shared->active=0;voice_unmap_api(voice_shared);voice_shared=0;}
 if(voice_mapping){CloseHandle(voice_mapping);voice_mapping=0;}
 if(voice_process&&voice_wait_api&&voice_wait_api(voice_process,0)==0){CloseHandle(voice_process);voice_process=0;}
}
static void voice_open(void){H core=GetModuleHandleW(L("coredll.dll"));W name[64],args[64];U32 pi[4]={0},si[17]={68},session;W*out;
 voice_close();if(voice_process){logline(L("Voice: previous private listener is still exiting; reopen Homebrew shortly."));return;}
 voice_create_api=(VOICECREATE)oemexport(core,L("CreateFileMappingW"));voice_map_api=(VOICEMAP)oemexport(core,L("MapViewOfFile"));
 voice_unmap_api=(VOICEUNMAP)oemexport(core,L("UnmapViewOfFile"));voice_wait_api=(VOICEWAIT)oemexport(core,L("WaitForSingleObject"));
 if(!voice_create_api||!voice_map_api||!voice_unmap_api||!voice_wait_api){logline(L("Voice: shared-memory API unavailable."));return;}
 if(GetFileAttributesW(L("\\DiskA3\\GMarket-v2\\AzeraVoice.exe"))==0xffffffffu){logline(L("Voice: private listener missing internally; run Repair."));return;}
 session=GetTickCount()+ ++voice_session_counter;voice_map_name(name,session);
 voice_mapping=voice_create_api((H)0xffffffffu,0,4,0,sizeof(VoiceShared),name);
 if(!voice_mapping||GetLastError()==183){if(voice_mapping)CloseHandle(voice_mapping);voice_mapping=0;logline(L("Voice: mapping creation failed or name already exists; no listener started."));return;}
 voice_shared=(VoiceShared*)voice_map_api(voice_mapping,0xf001f,0,0,sizeof(VoiceShared));
 if(!voice_shared){voice_close();logline(L("Voice: mapping view failed."));return;}
 /* New anonymous mapping is zero initialized by CE. */
 voice_shared->magic=VOICE_MAGIC;voice_shared->version=1;voice_shared->session=session;
 voice_shared->heartbeat=GetTickCount();voice_shared->active=1;voice_wakes=voice_stops=0;voice_last_state=0xffffffffu;
 out=controller_copy(args,L("--session "));{U32 j;for(j=0;j<8;j++)*out++=name[14+j];*out=0;}
 if(!CreateProcessW(L("\\DiskA3\\GMarket-v2\\AzeraVoice.exe"),args,0,0,0,0,0,0,si,pi)){voice_close();logline(L("Voice: private listener could not start; internal music analysis uses decoder PCM independently."));return;}
 voice_process=(H)pi[0];if(pi[1])CloseHandle((H)pi[1]);logline(L("Voice: private Nuance listener started; awaiting verified initialization and PCM."));
}
static void voice_push(const short*pcm,U32 n){U32 i,w,pending;if(!voice_shared||!pcm||!n)return;
 w=voice_shared->write_index;pending=w-voice_shared->read_index;
 if(n>VOICE_CAPACITY||pending>VOICE_CAPACITY||n>VOICE_CAPACITY-pending){voice_shared->dropped++;return;}
 for(i=0;i<n;i++)voice_shared->samples[(w+i)&(VOICE_CAPACITY-1)]=pcm[i];
 __asm__ volatile("" ::: "memory");
 voice_shared->write_index=w+n;
}
static void voice_poll(U32 now,int capture){W text[180],*out;U32 state;
 if(!voice_shared)return;voice_shared->heartbeat=now;voice_shared->capture=(U32)(capture!=0);
 state=voice_shared->state;if(gm_logging&&state!=voice_last_state){U32 i;const W*hex=L("0123456789ABCDEF");voice_last_state=state;out=controller_copy(text,L("Voice state: "));out=controller_number(out,(int)state);out=controller_copy(out,L(" error=0x"));for(i=0;i<8;i++)*out++=hex[(voice_shared->error>>(28-i*4))&15];*out=0;logline(text);}
 if(gm_logging&&now-voice_summary>=10000){voice_summary=now;out=controller_copy(text,L("Voice PCM: capture="));out=controller_number(out,capture);out=controller_copy(out,L(" dropped_buffers="));out=controller_number(out,(int)voice_shared->dropped);out=controller_copy(out,L(" pending_samples="));out=controller_number(out,(int)(voice_shared->write_index-voice_shared->read_index));out=controller_copy(out,L(" dialogs="));controller_number(out,(int)voice_shared->dialogs);logline(text);}
 if(voice_shared->wakes!=voice_wakes){voice_wakes=voice_shared->wakes;logline(L("Voice: exact Hey Jarvis recognized by private Nuance engine."));kk_wake_reply(1);}
 if(voice_shared->commands!=voice_stops){voice_stops=voice_shared->commands;logline(L("Voice: exact command recognized within wake window."));
  voice_execute_command(voice_shared->command_id);
 }
 if(voice_process&&voice_wait_api(voice_process,0)==0){logline(L("Voice: private listener exited; see internal Azera-voice log."));voice_close();}
}

#endif

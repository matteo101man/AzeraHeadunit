/* Native lyrics page. Filesystem work stays on its retained worker; selecting
 * cues uses verified playback positions, never a guessed wall-clock timer. */
#include "../runtime/lyrics.c"
#include "../runtime/codec-clock.c"
typedef struct {W path[260],track[260];GM_LRC cues;uint8_t bytes[GM_LRC_BYTES+1];H file;volatile U32 cancel;U32 error,result;} GM_LYRICS_JOB;
static GM_LYRICS_JOB gm_lyrics_job;static H gm_lyrics_thread,gm_lyrics_process;
static GM_CODEC_CLOCK gm_lyrics_clock;static U32 gm_lyrics_started,gm_lyrics_closing,gm_lyrics_ready,gm_lyrics_last_poll,gm_lyrics_cue=0xffffffffu;
static W gm_lyrics_track[260],gm_lyrics_selected[260];static int gm_lyrics_advance;
static U32 gm_lyrics_phone_enabled;
static int gm_lyrics_eq(const W*a,const W*b){U32 i;for(i=0;i<260;i++){W x=a[i],y=b[i];if(x>='A'&&x<='Z')x+=32;if(y>='A'&&y<='Z')y+=32;if(x!=y)return 0;if(!x)return 1;}return 0;}
static int gm_lyrics_path(W*out,const W*in){U32 i;for(i=0;i<260;i++){out[i]=in[i];if(!in[i])return 1;}out[0]=0;return 0;}
static int gm_lyrics_extension(W*out,const W*track){U32 n=0,dot=0;while(n<255&&track[n]){if(track[n]=='.')dot=n;if(track[n]=='\\')dot=0;n++;}if(track[n]||!dot)return 0;for(n=0;n<dot;n++)out[n]=track[n];out[n++]='.';out[n++]='l';out[n++]='r';out[n++]='c';out[n]=0;return 1;}
static int gm_lyrics_is_lrc(const W*path){U32 n=0;while(n<260&&path[n])n++;return n>=4&&n<260&&path[n-4]=='.'&&(path[n-3]=='l'||path[n-3]=='L')&&(path[n-2]=='r'||path[n-2]=='R')&&(path[n-1]=='c'||path[n-1]=='C');}
static U32 gm_lyrics_read_job(void*arg){GM_LYRICS_JOB*j=arg;U32 n=0;
 j->error=0;j->result=GM_LRC_EMPTY;
 if(j->file){if(!CloseHandle(j->file)){j->error=GetLastError();return 0;}j->file=0;}
 if(j->cancel)return 0;gm_lrc_clear(&j->cues);
 j->file=CreateFileW(j->path,0x80000000u,1,0,3,0,0);
 if(j->file==(H)0xffffffffu){j->file=0;j->error=GetLastError();if(!j->error)j->error=2;return 0;}
 if(!ReadFile(j->file,j->bytes,sizeof j->bytes,&n,0)){j->error=GetLastError();if(!j->error)j->error=13;}
 if(!CloseHandle(j->file)){j->error=GetLastError();if(!j->error)j->error=6;}else j->file=0;
 if(!j->error&&!j->cancel)j->result=gm_lrc_parse(&j->cues,j->bytes,n);
 {U32 i;volatile uint8_t*p=j->bytes;for(i=0;i<sizeof j->bytes;i++)p[i]=0;}return 0;
}
static int gm_lyrics_start(const W*path,const W*track){U32 id;
 if(gm_lyrics_thread||gm_lyrics_closing||!gm_lyrics_path(gm_lyrics_job.path,path)||!gm_lyrics_path(gm_lyrics_job.track,track))return 0;
 gm_lyrics_ready=0;gm_lyrics_job.cancel=0;gm_lyrics_cue=0xffffffffu;
 gm_lyrics_thread=CreateThread(0,0,gm_lyrics_read_job,&gm_lyrics_job,0,&id);
 if(!gm_lyrics_thread){gm_lyrics_job.error=GetLastError();if(!gm_lyrics_job.error)gm_lyrics_job.error=8;return 0;}return 1;
}
static U32 gm_lyrics_export(void*unused){H module;(void)unused;module=GetModuleHandleW(L("LibMMCodec.dll"));return module?(U32)GetProcAddressW(module,L("lmmCodecGetImageWidth")):0;}
static int gm_lyrics_read(void*unused,U32 address,void*out,U32 bytes){U32 got=0;(void)unused;return gm_lyrics_process&&ReadProcessMemory(gm_lyrics_process,(void*)address,out,bytes,&got)&&got==bytes;}
static void gm_lyrics_open(void){gm_lyrics_started=1;gm_lyrics_last_poll=GetTickCount()-250;}
static int gm_lyrics_select(const W*path){if(!gm_lyrics_is_lrc(path))return 0;if(gm_lyrics_thread||gm_lyrics_closing){controller_status=L("Lyrics file reader is still busy.");return 1;}gm_lyrics_open();gm_lyrics_path(gm_lyrics_selected,path);gm_lyrics_start(path,gm_lyrics_clock.valid?gm_lyrics_clock.path:L(""));gm_page=21;return 1;}
static int gm_lyrics_poll(void){U32 now=GetTickCount(),previous=gm_lyrics_cue,was=gm_lyrics_clock.valid,paused=gm_lyrics_clock.paused;W next[260];GM_CODEC_READER reader={0,gm_lyrics_export,gm_lyrics_read};int changed=0;U32 interval;
 if(gm_lyrics_thread&&WaitForSingleObject(gm_lyrics_thread,0)==0){if(CloseHandle(gm_lyrics_thread)){gm_lyrics_thread=0;gm_lyrics_ready=!gm_lyrics_closing&&!gm_lyrics_job.error&&gm_lyrics_job.result==GM_LRC_OK;changed=1;}}
 if(gm_lyrics_closing){if(!gm_lyrics_thread&&gm_lyrics_job.file){U32 id;gm_lyrics_job.cancel=1;gm_lyrics_thread=CreateThread(0,0,gm_lyrics_read_job,&gm_lyrics_job,0,&id);}return changed;}
 /* Skip OEM LibMMCodec ReadProcessMemory while AzeraMusic owns USB/Decades/Karaoke playback. */
 if(gm_page!=21&&(gm_page==27||gm_usb_on())){if(gm_lyrics_clock.valid||gm_lyrics_cue!=0xffffffffu){gm_lyrics_clock.valid=0;gm_lyrics_cue=0xffffffffu;return 1;}return changed;}
 interval=(gm_page==21||gm_lyrics_ready)?100u:500u;
 if(!gm_lyrics_started||now-gm_lyrics_last_poll<interval)return changed;gm_lyrics_last_poll=now;
 if(!gm_lyrics_process){U32 pid=0;GetWindowThreadProcessId(app,&pid);if(pid)gm_lyrics_process=OpenProcess(0x10,0,pid);}
 gm_codec_clock_read(&reader,(gm_ui_snapshot.valid&GM_VALID_SOURCE)&&gm_ui_snapshot.hardware_ready&&gm_ui_snapshot.initialization_ready&&(gm_ui_snapshot.source==GM_USB||gm_ui_snapshot.source==GM_CD),&gm_lyrics_clock);
 if(gm_lyrics_clock.valid){
  if(!gm_lyrics_eq(gm_lyrics_track,gm_lyrics_clock.path)){
   gm_lyrics_path(gm_lyrics_track,gm_lyrics_clock.path);gm_lyrics_ready=0;gm_lyrics_cue=0xffffffffu;gm_lyrics_advance=0;changed=1;
   if(gm_lyrics_thread)gm_lyrics_job.cancel=1;
  }
  if(!gm_lyrics_thread&&!gm_lyrics_eq(gm_lyrics_job.track,gm_lyrics_track)){
   if(gm_lyrics_selected[0]&&!gm_lyrics_job.track[0])gm_lyrics_path(next,gm_lyrics_selected);
   else if(!gm_lyrics_extension(next,gm_lyrics_track))next[0]=0;
   if(next[0])gm_lyrics_start(next,gm_lyrics_track);else gm_lyrics_path(gm_lyrics_job.track,gm_lyrics_track);
  }
  if(gm_lyrics_ready&&gm_lyrics_eq(gm_lyrics_job.track,gm_lyrics_track))gm_lyrics_cue=gm_lrc_at(&gm_lyrics_job.cues,gm_lyrics_clock.position_ms,gm_lyrics_advance);
 }else gm_lyrics_cue=0xffffffffu;
 return changed||was!=gm_lyrics_clock.valid||paused!=gm_lyrics_clock.paused||previous!=gm_lyrics_cue;
}
static void gm_lyrics_close(void){gm_lyrics_closing=1;gm_lyrics_job.cancel=1;gm_lyrics_ready=gm_lyrics_phone_enabled=0;gm_lyrics_clock.valid=0;}
static int gm_lyrics_drained(void){if(gm_lyrics_thread||gm_lyrics_job.file)return 0;if(gm_lyrics_process){if(!CloseHandle(gm_lyrics_process))return 0;gm_lyrics_process=0;}return 1;}
static void gm_lyrics_draw(H dc){const W*line;U32 units;W text[100],*out;
 if(gm_lyrics_thread){gm_status_badge(dc,GM_ICON_LOADING,L("Loading lyrics. Playback continues."),372,80,56);return;}
 if(!gm_lyrics_clock.valid)gm_status_badge(dc,GM_ICON_UNAVAILABLE,L("Waiting for a verified music playback clock. No microphone is used."),372,74,56);
 else label(dc,gm_lyrics_clock.paused?L("Paused"):L("Synchronized lyrics"),30,72,740,30,18,rgb(29,61,99),0);
 if(gm_lyrics_clock.valid&&gm_lyrics_ready){
  if(gm_lyrics_cue!=0xffffffffu&&gm_lyrics_cue){line=gm_lrc_text(&gm_lyrics_job.cues,gm_lyrics_cue-1,&units);label(dc,line,65,140,670,48,20,rgb(100,134,155),0);}
  shape(dc,1,45,198,710,88,28,rgb(227,255,251),rgb(72,117,171),2);
  line=gm_lyrics_cue==0xffffffffu?L("♪"):gm_lrc_text(&gm_lyrics_job.cues,gm_lyrics_cue,&units);label(dc,line,65,208,670,68,28,rgb(29,61,99),0);
  {U32 next=gm_lyrics_cue==0xffffffffu?0:gm_lyrics_cue+1;if(next<gm_lyrics_job.cues.count){line=gm_lrc_text(&gm_lyrics_job.cues,next,&units);label(dc,line,65,296,670,42,20,rgb(100,134,155),0);}}
 }else label(dc,gm_lyrics_job.result==GM_LRC_INVALID?L("Lyrics file is malformed."):gm_lyrics_ready?L("Lyrics loaded. Waiting for this song."):L("Choose a .lrc file in USB / SSD files."),45,188,710,110,22,rgb(29,61,99),0);
 {int i,kinds[]={GM_ICON_PREVIOUS,GM_ICON_REFRESH,GM_ICON_NEXT,GM_ICON_LIST};for(i=0;i<4;i++){int x=50+i*180;gm_puffy_button(dc,x,350,160,58,1,0);gm_action_icon(dc,kinds[i],x,350,160,58,1);}}
 out=controller_copy(text,L("Lyrics timing: "));out=controller_signed_number(out,gm_lyrics_advance);controller_copy(out,L(" ms (positive = earlier)"));label(dc,text,30,410,740,24,15,rgb(29,61,99),0);
}
static void gm_lyrics_tap(int x,int y){U32 i;if(y<350||y>=408||x<50||x>=750)return;i=(U32)(x-50)/180;if((x-50)%180>=160)return;
 if(i==0&&gm_lyrics_advance<10000)gm_lyrics_advance+=250;
 if(i==1)gm_lyrics_advance=0;
 if(i==2&&gm_lyrics_advance>-10000)gm_lyrics_advance-=250;
 if(i==3){gm_page=13;gm_storage_open();}
 if(gm_lyrics_ready&&gm_lyrics_clock.valid)gm_lyrics_cue=gm_lrc_at(&gm_lyrics_job.cues,gm_lyrics_clock.position_ms,gm_lyrics_advance);
}

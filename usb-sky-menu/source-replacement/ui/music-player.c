/* USB music: G Market's Now Playing page and the control side of
 * AzeraMusic.exe (FFmpeg MP3/AAC/ALAC/FLAC/WAV player, started next to
 * GMarket.exe). Playing a file also asks the car for the USB source
 * (AD 02 01 00, as the factory LibUSB does) so its amplifier takes the head
 * unit's music output. The player keeps running while other pages are open. */
#include "../runtime/music-shared.h"
static int gm_cloud_art_draw(H dc,int x,int y);   /* ui/cloud.c: 96x96 album art (GET /art) for the song shown, 0 = none yet */
static H gm_music_map;static GM_MUSIC_SHARED*gm_music;static U32 gm_music_active,gm_music_launched_at,gm_music_launches;
static int gm_music_is_audio(const W*name){static const char*ext[]={"mp3","m4a","aac","flac","wav","mp4","alac",0};U32 i,k,len=0,dot=0;
 while(name[len]){if(name[len]=='.')dot=len;len++;}if(!dot)return 0;
 for(k=0;ext[k];k++){for(i=0;ext[k][i]&&name[dot+1+i]&&(name[dot+1+i]|32)==ext[k][i];i++){}if(!ext[k][i]&&!name[dot+1+i])return 1;}return 0;}
static int gm_music_map_open(void){
 if(!gm_music_map)gm_music_map=CreateFileMappingW((H)0xffffffffu,0,4,0,sizeof(GM_MUSIC_SHARED),L("AzeraMusic.Control.v1"));
 if(!gm_music&&gm_music_map)gm_music=MapViewOfFile(gm_music_map,2,0,0,sizeof(GM_MUSIC_SHARED));return gm_music!=0;}
static int gm_music_alive(U32 now){
 if(!gm_music||gm_music->magic!=GM_MUSIC_MAGIC||gm_music->size!=sizeof(GM_MUSIC_SHARED))return 0;
 return (int)(now-gm_music->heartbeat)<(gm_music->state==GM_MUSIC_LOADING?10000:4500);}
static void gm_music_launch(U32 now){W path[260];U32 pi[4]={0,0,0,0};
 if(gm_music_alive(now)||(gm_music_launches&&(U32)(now-gm_music_launched_at)<4000))return;
 gm_music_launched_at=now;gm_music_launches++;
 if(gm_iphone_sibling(path,L("AzeraMusic.exe"))&&CreateProcessW(path,0,0,0,0,0,0,0,0,pi)){if(pi[0])CloseHandle((H)pi[0]);if(pi[1])CloseHandle((H)pi[1]);}}
static U32 gm_music_seen_alive,gm_music_deaths,gm_music_launch_mark,gm_music_failed;
static U32 gm_music_failed_view(void){return gm_music_failed;}
static void gm_music_retry_allowed(void){gm_music_deaths=0;gm_music_failed=0;gm_music_launch_mark=gm_music_launches;}
static U32 gm_mc_last_t,gm_mc_last_track,gm_mc_valid;
static void gm_music_clock_reset(void){gm_mc_last_t=0;gm_mc_last_track=0xffffffffu;gm_mc_valid=0;}
static int gm_music_cmd_switching(void){
 if(!gm_music||gm_music->command_seq==gm_music->done_seq)return 0;
 {U32 c=gm_music->command;return c==GM_MUSIC_CMD_PLAY||c==GM_MUSIC_CMD_NEXT||c==GM_MUSIC_CMD_PREV||c==GM_MUSIC_CMD_STOP;}}
/* Shared lock-free monotonic playback clock: seqlock snapshot of
 * (position_ms, position_tick, state, track), signed preemption-safe
 * extrapolation across DMA blocks, and 80 ms monotonic anti-jitter guard. */
static U32 gm_music_time_ms(U32 now){
 U32 seq1,seq2,pos=0,pt=0,st=GM_MUSIC_IDLE,trk=0,t;int tries,d;
 if(!gm_music||!gm_music_alive(now)){gm_music_clock_reset();return 0;}
 if(gm_music_cmd_switching()){gm_music_clock_reset();return 0;}
 for(tries=0;tries<4;tries++){
  seq1=gm_music->pos_seq;
  if(seq1&1u)continue;
  __asm__ volatile("":::"memory");
  pos=gm_music->position_ms;pt=gm_music->position_tick;st=gm_music->state;trk=gm_music->track;
  __asm__ volatile("":::"memory");
  seq2=gm_music->pos_seq;
  if(seq1==seq2)break;
 }
 if(tries==4){
  if(gm_mc_valid)return gm_mc_last_t;
  pos=gm_music->position_ms;pt=gm_music->position_tick;st=gm_music->state;trk=gm_music->track;
 }
 if(gm_music_cmd_switching()){gm_music_clock_reset();return 0;}
 if(st!=GM_MUSIC_PLAYING||pt==0){
  gm_mc_last_t=pos;gm_mc_last_track=trk;gm_mc_valid=1;
  return pos;}
 d=(int)(now-pt);
 if(d<0)d=0;else if(d>=350)d=350;
 t=pos+(U32)d;
 if(gm_mc_valid&&trk==gm_mc_last_track&&t<gm_mc_last_t){
  U32 back=gm_mc_last_t-t;
  if(back<=80u)t=gm_mc_last_t;
 }
 gm_mc_last_t=t;gm_mc_last_track=trk;gm_mc_valid=1;
 return t;}
static void gm_music_command(U32 command){
 if(!gm_music_map_open())return;
 if(command==GM_MUSIC_CMD_PLAY||command==GM_MUSIC_CMD_STOP||command==GM_MUSIC_CMD_NEXT||command==GM_MUSIC_CMD_PREV)gm_music_clock_reset();
 gm_music->command=command;__asm__ volatile("":::"memory");gm_music->command_seq++;}
static void gm_music_play(const W*path){U32 i,now=GetTickCount();
 if(!gm_music_map_open()){controller_status=L("Music player unavailable.");gm_ui_sound(GM_SFX_ERROR);return;}
 for(i=0;i<259&&path[i];i++)gm_music->path[i]=path[i];gm_music->path[i]=0;
 gm_music->start_ms=0;gm_music->flags=0;
 gm_music_retry_allowed();gm_music->viewer=now|1u;gm_music_active=1;gm_music_launch(now);gm_music_command(GM_MUSIC_CMD_PLAY);
 gm_runtime_source_request(GM_MODE_USB);gm_page=25;gm_ui_sound(GM_SFX_OPEN);}
/* Crash guard: a player that dies (or never comes up) is restarted at most a
 * couple of times; after that G Market stops relaunching it, so CE's "unexpected
 * error" box cannot repeat every few seconds, says so on screen and asks the
 * launcher to copy the logs to the USB stick. A new Play tap allows a retry. */
static void gm_music_poll(U32 now){if(!gm_music_active||!gm_music)return;gm_music->viewer=now|1u;
 if(gm_music_alive(now)){gm_music_seen_alive=1;gm_music_launch_mark=gm_music_launches;return;}
 if(gm_music_failed)return;
 if(gm_music_seen_alive){char r[120],*o;gm_music_seen_alive=0;gm_music_deaths++;
  o=gm_autolog_cat(r,"music player AzeraMusic.exe stopped unexpectedly (state ");o=gm_autolog_num(o,gm_music->state);o=gm_autolog_cat(o,", deaths ");gm_autolog_num(o,gm_music_deaths);
  logline(L("Music: AzeraMusic.exe stopped unexpectedly."));gm_autolog_request(r);}
 if(gm_music_deaths>=2||gm_music_launches-gm_music_launch_mark>=3){gm_music_failed=1;
  if(!gm_music_deaths)gm_autolog_request("music player AzeraMusic.exe never came up (3 launches)");
  controller_status=L("The music player closed unexpectedly. Logs were copied to the USB stick.");gm_ui_sound(GM_SFX_ERROR);return;}
 /* Restart the player if it stopped while music was wanted (it re-reads the pending command). */
 gm_music_launch(now);}
static void gm_music_close(void){if(gm_music){gm_music->viewer=0;gm_music_command(GM_MUSIC_CMD_QUIT);}gm_music_active=0;}
static W*gm_music_time(W*o,U32 ms){U32 s=ms/1000;o=controller_number(o,(int)(s/60));*o++=':';*o++=(W)('0'+(s%60)/10);*o++=(W)('0'+s%10);*o=0;return o;}
static void gm_music_draw(H dc){W line[200],*o;U32 now=GetTickCount(),state=gm_music&&gm_music_alive(now)?gm_music->state:GM_MUSIC_LOADING,pos=0,dur=0;int bar;
 shape(dc,1,60,66,680,240,22,rgb(241,251,255),rgb(72,117,171),2);
 if(!gm_cloud_art_draw(dc,80,86))gm_symbol(dc,GM_ICON_DISC,80,86,96,1);
 if(gm_music&&(gm_music->title[0]||gm_music->file[0]))label(dc,gm_music->title[0]?gm_music->title:gm_music->file,196,86,530,40,22,rgb(29,61,99),1);
 else label(dc,L("Starting the music player..."),196,86,530,40,20,rgb(29,61,99),1);
 if(gm_music&&gm_music->artist[0])label(dc,gm_music->artist,196,126,530,32,17,rgb(72,117,171),0);
 o=line;if(gm_music&&gm_music->tracks){o=controller_copy(o,L("Track "));o=controller_number(o,(int)gm_music->track);o=controller_copy(o,L(" of "));o=controller_number(o,(int)gm_music->tracks);}
 o=controller_copy(o,state==GM_MUSIC_PAUSED?L("  (paused)"):state==GM_MUSIC_ENDED?L("  (finished)"):state==GM_MUSIC_ERROR?L("  (can't play this file)"):state==GM_MUSIC_IDLE?L("  (stopped)"):L(""));
 label(dc,line,196,160,530,28,15,rgb(72,117,171),0);
 if(gm_music){pos=gm_music_time_ms(now);dur=gm_music->duration_ms;}
 shape(dc,1,96,214,608,14,7,rgb(214,232,248),rgb(140,170,200),1);
 bar=dur?(int)((unsigned long long)(pos>dur?dur:pos)*600/dur):0;if(bar>4)shape(dc,1,100,217,bar,8,4,rgb(72,117,171),rgb(72,117,171),1);
 o=gm_music_time(line,pos);o=controller_copy(o,L(" / "));gm_music_time(o,dur);label(dc,line,96,236,608,30,16,rgb(29,61,99),0);
 if(gm_music&&gm_music->rate){o=controller_number(line,(int)gm_music->rate);o=controller_copy(o,L(" Hz, "));o=controller_number(o,(int)gm_music->channels);controller_copy(o,L(" ch, car USB source"));label(dc,line,96,266,608,26,13,rgb(110,130,150),0);}
 gm_puffy_button(dc,96,320,140,64,1,0);gm_action_icon(dc,GM_ICON_PREVIOUS,96,320,140,64,1);
 gm_puffy_button(dc,252,320,140,64,1,0);gm_action_icon(dc,state==GM_MUSIC_PLAYING?GM_ICON_PAUSE:GM_ICON_PLAY,252,320,140,64,1);
 gm_puffy_button(dc,408,320,140,64,1,0);gm_action_icon(dc,GM_ICON_NEXT,408,320,140,64,1);
 gm_puffy_button(dc,564,320,140,64,1,0);gm_action_icon(dc,GM_ICON_STOP,564,320,140,64,1);
}
static void gm_music_tap(int x,int y){U32 state;
 if(y<320||y>=384||!gm_music_map_open())return;state=gm_music->state;gm_music->viewer=GetTickCount()|1u;gm_music_active=1;gm_music_launch(GetTickCount());
 if(x>=96&&x<236)gm_music_command(GM_MUSIC_CMD_PREV);
 else if(x>=252&&x<392){if(state==GM_MUSIC_PLAYING)gm_music_command(GM_MUSIC_CMD_PAUSE);else if(state==GM_MUSIC_PAUSED)gm_music_command(GM_MUSIC_CMD_RESUME);
  else{gm_music_command(GM_MUSIC_CMD_PLAY);gm_runtime_source_request(GM_MODE_USB);}}
 else if(x>=408&&x<548)gm_music_command(GM_MUSIC_CMD_NEXT);
 else if(x>=564&&x<704)gm_music_command(GM_MUSIC_CMD_STOP);
}

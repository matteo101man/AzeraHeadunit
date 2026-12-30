/* Home "USB" source (1.9.6): plays the "Music" folder on the USB stick
 * (\DiskB\Music, or \DiskA3\Music) through AzeraMusic.exe, the same player as
 * Now playing / Karaoke. Its folder is the playlist, so Previous / Next seek
 * through the songs there.
 *
 * Songs with a matching "<same name>.lrc" (made with fetch-lrc.py) get:
 *  - the current lyric line (and the next one) in K.K.'s speech bubble;
 *  - K.K.'s mouth timed from the lyrics: closed between lines, one opening per
 *    sung syllable (counted from the line's vowels, or the word times of an
 *    enhanced LRC), shaped by that syllable's vowel and scaled by the vocal
 *    energy K.K. hears. Without lyrics he falls back to the audio alone.
 * Lyrics are parsed with runtime/karaoke-lyrics.c (same as the Karaoke page).
 *
 * The bubble, word colours and mouth also serve the phone's song: ui/cloud.c
 * fetches its LRC (GET /lyrics) and loads it into gm_usb_song with
 * gm_usb_src=1; the song clock then comes from the phone's now-playing report
 * (gm_np_time). The USB Music folder always wins when it plays. */
static const W*gm_usb_roots[2]={L("\\DiskB\\Music"),L("\\DiskA3\\Music")};
static W gm_usb_folder[200];          /* folder being played, empty = USB source off */
static KL_SONG gm_usb_song;static int gm_usb_lyrics;   /* lyrics loaded for gm_usb_loaded */
static W gm_usb_loaded[100];          /* file name the lyrics belong to */
static int gm_usb_line=-2;static U32 gm_usb_state_seen=0xffffffffu;static int gm_usb_sync_ms;
static W gm_usb_title[64];static int gm_usb_toast_due;   /* new song: toast its title once it is playing (tags read) */
/* 2.0.17: internet radio plays on the home page too (K.K. listens, Previous / Next
 * change station), instead of opening Now playing. The globe hands over its station
 * list (ui/radio-globe.c gm_globe_station_play); gm_usb_radio marks this source.
 * Decades (offline USB vintage radio, ui/decades-radio.c) uses the same home
 * flow: gm_usb_decades=1, Previous/Next shift stations and seek to each
 * station's live continuous broadcast clock with a short FM tuning static burst. */
#define GM_USB_RADIO_MAX 100
static int gm_usb_radio;static U32 gm_usb_radio_n,gm_usb_radio_i;static char gm_usb_radio_url[GM_USB_RADIO_MAX][200];static W gm_usb_radio_name[GM_USB_RADIO_MAX][48];
#define GM_USB_DECADES_MAX 64
static int gm_usb_decades;static U32 gm_usb_decades_n,gm_usb_decades_i;
static W gm_usb_decades_path[GM_USB_DECADES_MAX][200];
static W gm_usb_decades_name[GM_USB_DECADES_MAX][48];
static char gm_usb_decades_id[GM_USB_DECADES_MAX][36];
static U32 gm_usb_decades_dur[GM_USB_DECADES_MAX];
static U32 gm_decades_live_ms(const char*station_id,U32 duration_ms,U32 now_tick);   /* ui/decades-radio.c */
static U32 gm_decades_random_jump(const char*station_id,U32 duration_ms,U32 now_tick);
static void gm_decades_toast_text(const char*station_id,const W*fallback_name,U32 pos_ms,int show_time,W*out,U32 cap);
static void gm_decades_home_freq(const char*station_id,const W*fallback_name,U32 pos_ms,W*out,U32 cap);
static U32 gm_decades_station_index(const char*station_id);   /* 1-based index into gm_dec_all, or 0 */
static void gm_decades_save_last(const char*station_id);
static void gm_decades_cancel_autostart(void);
static int gm_usb_is_radio(void);static int gm_usb_is_decades(void);
static int gm_usb_src;   /* whose lyrics gm_usb_song holds: 0 the USB player's file, 1 the phone's song (ui/cloud.c) */
static int gm_np_playing(U32 now);static U32 gm_np_time(U32 now);static int gm_np_lyrics_on(void);static void gm_np_lyrics_lost(void);   /* ui/cloud.c */
static int gm_usb_prefix(const W*path,const W*folder){U32 i;for(i=0;folder[i];i++)if(ks_lower(path[i])!=ks_lower(folder[i]))return 0;return path[i]=='\\';}
static int gm_usb_play_pending(void){return gm_music&&gm_music->command_seq!=gm_music->done_seq&&gm_music->command==GM_MUSIC_CMD_PLAY;}
/* On while the player is playing (or paused on) a song from the Music folder. */
static int gm_usb_on(void){U32 now=GetTickCount();int live_state;
 if(!gm_music||!gm_music_active||gm_music_failed)return 0;
 live_state=!gm_music_alive(now)||gm_usb_play_pending()||gm_music->state==GM_MUSIC_PLAYING||gm_music->state==GM_MUSIC_PAUSED||gm_music->state==GM_MUSIC_LOADING;
 if(gm_usb_decades)return gm_usb_decades_n&&live_state;
 if(gm_usb_radio)return gm_music->path[0]=='h'&&gm_music->path[1]=='t'&&live_state;
 return gm_usb_folder[0]&&gm_usb_prefix(gm_music->path,gm_usb_folder)&&live_state;}
static int gm_usb_playing(void){return gm_usb_on()&&gm_music_alive(GetTickCount())&&gm_music->state==GM_MUSIC_PLAYING;}
static int gm_usb_is_scripted(void){return gm_usb_on()&&!gm_usb_decades&&!gm_usb_radio;}
static int gm_usb_scripted_playing(void){return gm_usb_is_scripted()&&gm_music_alive(GetTickCount())&&gm_music->state==GM_MUSIC_PLAYING;}
static void gm_usb_play_pause(void){if(gm_usb_on())gm_music_command(gm_music->state==GM_MUSIC_PAUSED?GM_MUSIC_CMD_RESUME:GM_MUSIC_CMD_PAUSE);}
/* First song (by name) in the first Music folder that has one; 1.9.7: a song
 * with a matching .lrc wins, so the lyrics show from the first tap. */
static int gm_usb_has_lrc(const W*root,const W*name){W p[320],*o=ks_cat(p,root);U32 i,dot=0;
 *o++='\\';for(i=0;name[i];i++)if(name[i]=='.')dot=i;for(i=0;i<(dot?dot:99)&&name[i];i++)*o++=name[i];ks_cat(o,L(".lrc"));return ks_exists(p);}
static int gm_usb_first(W*out){U32 r;
 for(r=0;r<2;r++){GM_STORAGE_FIND fd;H h;W pattern[220],best[100];int best_lrc=0;best[0]=0;
  ks_cat(ks_cat(pattern,gm_usb_roots[r]),L("\\*"));h=FindFirstFileW(pattern,&fd);if(h==(H)0xffffffffu)continue;
  do{U32 i;int lrc;if(fd.attr&16||!gm_music_is_audio(fd.name))continue;lrc=gm_usb_has_lrc(gm_usb_roots[r],fd.name);
   for(i=0;best[i]&&fd.name[i]&&ks_lower(best[i])==ks_lower(fd.name[i]);i++){}
   if(!best[0]||lrc>best_lrc||(lrc==best_lrc&&ks_lower(fd.name[i])<ks_lower(best[i]))){for(i=0;i<99&&fd.name[i];i++)best[i]=fd.name[i];best[i]=0;best_lrc=lrc;}
  }while(FindNextFileW(h,&fd));FindClose(h);
  if(best[0]){W*o=ks_cat(out,gm_usb_roots[r]);*o++='\\';ks_cat(o,best);return 1;}}
 return 0;}
/* 1.9.9: the folder search runs on a worker thread. On the car (1.9.8) the UI
 * thread's FindFirstFileW on \DiskB\Music never returned (a new file had
 * accented letters in its name); a thread stuck in a file-system call cannot be
 * killed, so G Market froze and blocked its own restart. Now the UI only waits. */
static volatile U32 gm_usb_find_state;   /* 0 idle, 1 searching, 2 found, 3 no songs */
static W gm_usb_found[320];static U32 gm_usb_find_at;static int gm_usb_find_warned;
static U32 gm_usb_find_run(void*unused){W p[320];U32 i;(void)unused;
 if(gm_usb_first(p)){for(i=0;i<319&&p[i];i++)gm_usb_found[i]=p[i];gm_usb_found[i]=0;gm_usb_find_state=2;}else gm_usb_find_state=3;return 0;}
static void gm_usb_lc_reset(void);
static void gm_usb_start(const W*path);
static void gm_usb_leave(void);
/* Home SM (Scripted Music) pill: start the Music folder, or pause / resume it. */
static void gm_usb_tap(void){U32 now=GetTickCount();H t;
 gm_decades_cancel_autostart();
 if(gm_usb_is_scripted()){gm_music_command(gm_music->state==GM_MUSIC_PAUSED?GM_MUSIC_CMD_RESUME:GM_MUSIC_CMD_PAUSE);selected=4;return;}
 if(gm_usb_on())gm_usb_leave();
 if(gm_usb_find_state==1){controller_status=now-gm_usb_find_at>4000u?L("The USB stick isn't responding. Remove it, check the Music folder on a PC, then try again."):L("Opening Scripted Music...");return;}
 gm_usb_find_state=1;gm_usb_find_at=now;gm_usb_find_warned=0;t=CreateThread(0,0,gm_usb_find_run,0,0,0);
 if(!t){gm_usb_find_state=0;controller_status=L("Couldn't start the Scripted Music search.");gm_ui_sound(GM_SFX_ERROR);return;}
 CloseHandle(t);controller_status=L("Opening Scripted Music...");}
static void gm_usb_start(const W*path){U32 i,now=GetTickCount();
 if(!gm_music_map_open()){controller_status=L("Music player unavailable.");gm_ui_sound(GM_SFX_ERROR);return;}
 gm_usb_radio=0;gm_usb_decades=0;selected=4;
 for(i=0;i<199&&path[i];i++)gm_usb_folder[i]=path[i];gm_usb_folder[i]=0;while(i&&gm_usb_folder[i]!='\\')i--;gm_usb_folder[i]=0;
 for(i=0;i<259&&path[i];i++)gm_music->path[i]=path[i];gm_music->path[i]=0;
 gm_music->start_ms=0;gm_music->flags=0;
 gm_music_retry_allowed();gm_music->viewer=now|1u;gm_music_active=1;gm_music_launch(now);gm_music_command(GM_MUSIC_CMD_PLAY);
 gm_runtime_source_request(GM_MODE_USB);gm_usb_loaded[0]=0;gm_usb_lyrics=0;gm_usb_line=-2;gm_usb_sync_ms=0;gm_usb_lc_reset();controller_status=L("Scripted Music");}
/* Play station k of the list the globe handed over, on the home page. */
static void gm_usb_radio_play(U32 k){U32 i,now=GetTickCount();
 gm_decades_cancel_autostart();
 if(!gm_usb_radio_n||k>=gm_usb_radio_n)return;
 if(!gm_music_map_open()){controller_status=L("Music player unavailable.");gm_ui_sound(GM_SFX_ERROR);return;}
 gm_usb_radio=1;gm_usb_decades=0;gm_usb_radio_i=k;gm_usb_folder[0]=0;
 for(i=0;i<199&&gm_usb_radio_url[k][i];i++)gm_music->path[i]=(W)(unsigned char)gm_usb_radio_url[k][i];gm_music->path[i]=0;
 gm_music->start_ms=0;gm_music->flags=0;
 gm_music_retry_allowed();gm_music->viewer=now|1u;gm_music_active=1;gm_music_launch(now);gm_music_command(GM_MUSIC_CMD_PLAY);
 gm_runtime_source_request(GM_MODE_USB);gm_usb_loaded[0]=0;gm_usb_lyrics=0;gm_usb_line=-2;gm_usb_sync_ms=0;gm_usb_lc_reset();gm_usb_toast_due=1;controller_status=L("Internet radio");}
static W gm_usb_jump_toast[160],gm_usb_dec_last_toast[160],gm_usb_dec_freq_buf[32];
static U32 gm_usb_dec_last_pos;
static void gm_usb_decades_toast(U32 k,U32 pos_ms,int show_time){U32 idx;
 if(k>=GM_USB_DECADES_MAX)return;
 gm_usb_dec_last_pos=pos_ms;
 gm_decades_toast_text(gm_usb_decades_id[k],gm_usb_decades_name[k],pos_ms,show_time,gm_usb_jump_toast,160);
 gm_decades_toast_text(gm_usb_decades_id[k],gm_usb_decades_name[k],pos_ms,0,gm_usb_dec_last_toast,160);
 idx=gm_decades_station_index(gm_usb_decades_id[k]);
 notice_until=0;gm_toast_show(GM_TOAST_DECADES,gm_usb_jump_toast,idx);}
static const W*gm_usb_decades_home_freq(void){U32 k=gm_usb_decades_i,pos;
 if(!gm_usb_decades_n||k>=GM_USB_DECADES_MAX)return L("Decades");
 pos=(gm_music&&gm_music->state==GM_MUSIC_PLAYING)?gm_music->position_ms:gm_usb_dec_last_pos;
 gm_decades_home_freq(gm_usb_decades_id[k],gm_usb_decades_name[k],pos,gm_usb_dec_freq_buf,32);
 return gm_usb_dec_freq_buf[0]?gm_usb_dec_freq_buf:L("Decades");}
static U32 gm_usb_decades_logo_idx(void){
 if(!gm_usb_is_decades()||!gm_usb_decades_n||gm_usb_decades_i>=GM_USB_DECADES_MAX)return 0;
 return gm_decades_station_index(gm_usb_decades_id[gm_usb_decades_i]);}
/* Tune Decades station k at its live continuous broadcast position with FM static. */
static void gm_usb_decades_play(U32 k){U32 i,now=GetTickCount(),pos;
 if(!gm_usb_decades_n||k>=gm_usb_decades_n)return;
 if(!gm_music_map_open()){controller_status=L("Music player unavailable.");gm_ui_sound(GM_SFX_ERROR);return;}
 gm_usb_radio=0;gm_usb_decades=1;gm_usb_decades_i=k;gm_usb_folder[0]=0;selected=2;
 for(i=0;i<199&&gm_usb_decades_path[k][i];i++)gm_music->path[i]=gm_usb_decades_path[k][i];gm_music->path[i]=0;
 pos=gm_decades_live_ms(gm_usb_decades_id[k],gm_usb_decades_dur[k],now);
 gm_music->start_ms=pos;gm_music->flags=GM_MUSIC_FLAG_LOOP_ONE|GM_MUSIC_FLAG_TUNE_STATIC;
 gm_music_retry_allowed();gm_music->viewer=now|1u;gm_music_active=1;gm_music_launch(now);gm_music_command(GM_MUSIC_CMD_PLAY);
 gm_runtime_source_request(GM_MODE_USB);gm_usb_loaded[0]=0;gm_usb_lyrics=0;gm_usb_line=-2;gm_usb_sync_ms=0;gm_usb_lc_reset();gm_usb_toast_due=0;controller_status=L("Decades radio");
 gm_decades_save_last(gm_usb_decades_id[k]);
 gm_usb_decades_toast(k,pos,0);}
static int gm_usb_is_radio(void){return gm_usb_radio&&gm_usb_on();}
static int gm_usb_is_decades(void){return gm_usb_decades&&gm_usb_on();}
static void gm_usb_decades_random(void){U32 now=GetTickCount(),k=gm_usb_decades_i,pos;
 if(!gm_usb_is_decades()||!gm_usb_decades_n||k>=gm_usb_decades_n)return;
 pos=gm_decades_random_jump(gm_usb_decades_id[k],gm_usb_decades_dur[k],now);
 gm_usb_decades_play(k);
 gm_usb_decades_toast(k,pos,1);}
static void gm_usb_seek(int next){
 if(gm_usb_decades){if(gm_usb_on()&&gm_usb_decades_n)gm_usb_decades_play(next?(gm_usb_decades_i+1)%gm_usb_decades_n:(gm_usb_decades_i+gm_usb_decades_n-1)%gm_usb_decades_n);return;}
 if(gm_usb_radio){if(gm_usb_on()&&gm_usb_radio_n)gm_usb_radio_play(next?(gm_usb_radio_i+1)%gm_usb_radio_n:(gm_usb_radio_i+gm_usb_radio_n-1)%gm_usb_radio_n);return;}
 if(gm_usb_on()){gm_usb_lc_reset();gm_music_clock_reset();gm_music_command(next?GM_MUSIC_CMD_NEXT:GM_MUSIC_CMD_PREV);}}
/* Another source was chosen: pause the Music folder (it can be resumed from the tile). */
static void gm_usb_leave(void){if(gm_usb_on()&&(gm_music->state==GM_MUSIC_PLAYING||gm_music->state==GM_MUSIC_PAUSED))gm_music_command((gm_usb_radio||gm_usb_decades)?GM_MUSIC_CMD_STOP:GM_MUSIC_CMD_PAUSE);gm_usb_folder[0]=0;gm_usb_radio=0;gm_usb_decades=0;gm_decades_cancel_autostart();}
/* Song time: shared lock-free monotonic playback clock plus optional per-song
 * "<song>.lrc.sync" offset (- = lyrics earlier -> lookup clock ahead). */
static U32 gm_usb_time(U32 now){U32 base;long t;
 if(!gm_music||!gm_music_alive(now)||gm_music_cmd_switching())return 0;
 base=gm_music_time_ms(now);
 t=(long)base-(long)gm_usb_sync_ms;
 return t>0?(U32)t:0u;}
/* The lyrics clock and state, for whichever song gm_usb_song belongs to. */
static int gm_lyr_on(void){return gm_usb_src?gm_np_lyrics_on():gm_usb_on();}
static int gm_lyr_playing(U32 now){return gm_usb_src?gm_np_lyrics_on()&&gm_np_playing(now):gm_usb_on()&&gm_music_alive(now)&&gm_music->state==GM_MUSIC_PLAYING;}
static U32 gm_lyr_time(U32 now){return gm_usb_src?gm_np_time(now):gm_usb_time(now);}
/* Title for the song toast: the tag title, else the file name without its extension. */
static const W*gm_usb_banner(void){const W*s=gm_music->title[0]?gm_music->title:gm_music->file;U32 i,dot=0;
 if(gm_usb_decades)return gm_usb_decades_name[gm_usb_decades_i<GM_USB_DECADES_MAX?gm_usb_decades_i:0];
 if(gm_usb_radio)return gm_usb_radio_name[gm_usb_radio_i<GM_USB_RADIO_MAX?gm_usb_radio_i:0];
 for(i=0;i<63&&s[i];i++){gm_usb_title[i]=s[i];if(s[i]=='.')dot=i;}gm_usb_title[i]=0;if(!gm_music->title[0]&&dot)gm_usb_title[dot]=0;
 if(!gm_usb_title[0])return L("SM");return gm_usb_title;}
/* Load "<folder>\<stem>.lrc" (and optional ".lrc.sync") when the player moves to another file. */
static void gm_usb_load(void){W p[320],sp[330],*o;U32 i,dot=0;int n;
 for(i=0;i<99&&gm_music->file[i];i++)gm_usb_loaded[i]=gm_music->file[i];gm_usb_loaded[i]=0;
 gm_usb_lyrics=0;gm_usb_line=-2;gm_usb_sync_ms=0;gm_usb_toast_due=1;
 gm_usb_lc_reset();gm_music_clock_reset();
 if(!gm_usb_loaded[0]||gm_usb_radio||gm_usb_decades)return;   /* a radio station has no .lrc beside it */
 o=ks_cat(p,gm_usb_folder);*o++='\\';for(i=0;gm_usb_loaded[i];i++){if(gm_usb_loaded[i]=='.')dot=i;}
 for(i=0;i<(dot?dot:99)&&gm_usb_loaded[i];i++)*o++=gm_usb_loaded[i];ks_cat(o,L(".lrc"));
 n=ks_exists(p)?ks_read(p,65536):-1;
 if(n>0&&kl_parse(&gm_usb_song,ks_file,(U32)n,KL_LRC)){
  gm_usb_lyrics=1;
  ks_cat(ks_cat(sp,p),L(".sync"));
  gm_usb_sync_ms=ks_sync_read_path(sp);}
 {W line[160];o=controller_copy(line,gm_usb_lyrics?L("USB music: lyrics loaded for "):L("USB music: no lyrics for "));controller_copy(o,gm_usb_loaded);logline(line);}}
/* UI timer: returns 2 for full redraw (track/state/bubble-visibility changed),
 * 1 for bubble-only partial redraw (word highlight or line text inside an already-visible bubble),
 * 0 when nothing changed. */
static U32 gm_usb_word_key(U32 t);   /* below: cached word colours of the bubble */
/* Current line and word colours evaluated on every 20 ms tick (no 40 ms lag);
 * only signals dirty when the active line or word highlight actually changes. */
static int gm_usb_track(U32 now,int playing){int line=-1,was_vis,now_vis;static U32 wkey;U32 k,t=0;
 if(gm_usb_lyrics&&playing){
  t=gm_lyr_time(now);line=kl_line_at_ex(&gm_usb_song,t,0u,600u);}
 was_vis=gm_usb_line>=0;now_vis=line>=0;
 if(line!=gm_usb_line){gm_usb_line=line;wkey=gm_usb_lyrics&&playing&&line>=0?gm_usb_word_key(t):0;return (was_vis!=now_vis)?2:1;}
 k=gm_usb_lyrics&&playing&&line>=0?gm_usb_word_key(t):0;
 if(k!=wkey){wkey=k;return 1;}   /* word colours changed inside visible bubble */
 return 0;}
static int gm_usb_poll(U32 now){int changed=0;U32 state;static U32 dec_toast_at;
 if(gm_usb_find_state==2){gm_usb_find_state=0;gm_usb_start(gm_usb_found);notice_until=now+1800;return 2;}
 if(gm_usb_find_state==3){gm_usb_find_state=0;controller_status=L("No songs: put a Music folder on the USB stick.");gm_ui_sound(GM_SFX_ERROR);notice_until=now+3000;return 2;}
 if(gm_usb_find_state==1&&!gm_usb_find_warned&&now-gm_usb_find_at>5000u){gm_usb_find_warned=1;controller_status=L("The USB stick isn't responding. Remove it, check the Music folder on a PC, then try again.");
  logline(L("USB music: the Music folder search has not returned after 5 s (stick file system stuck)."));notice_until=now+5000;gm_ui_sound(GM_SFX_ERROR);return 2;}
 if(gm_usb_src&&gm_usb_on()){gm_usb_src=0;gm_usb_lyrics=0;gm_usb_line=-2;gm_usb_loaded[0]=0;gm_np_lyrics_lost();}   /* USB music wins over the phone song */
 if(gm_usb_src)return gm_usb_track(now,gm_lyr_playing(now));
 if(!gm_usb_on()){if(gm_usb_line!=-2||gm_usb_state_seen!=0xffffffffu){gm_usb_line=-2;gm_usb_state_seen=0xffffffffu;return 2;}return 0;}
 if(!gm_music_alive(now))return 0;
 state=gm_music->state;if(state!=gm_usb_state_seen){gm_usb_state_seen=state;changed=2;}
 {U32 i;for(i=0;i<99&&gm_music->file[i]==gm_usb_loaded[i]&&gm_usb_loaded[i];i++){}if(gm_music->file[i]!=gm_usb_loaded[i]){gm_usb_load();changed=2;}}
 if(gm_usb_toast_due&&state==GM_MUSIC_PLAYING){gm_usb_toast_due=0;
  if(gm_usb_decades)gm_usb_decades_toast(gm_usb_decades_i,gm_music->position_ms,0);
  else gm_toast_show(GM_TOAST_TEXT,gm_usb_banner(),0);changed=2;}
 /* Decades segment transitions happen at most once per broadcast segment; check at 2 Hz instead of 50 Hz. */
 if(gm_usb_decades&&state==GM_MUSIC_PLAYING&&gm_usb_decades_i<GM_USB_DECADES_MAX&&(U32)(now-dec_toast_at)>=500u){
  W cur_toast[160];U32 i;dec_toast_at=now;
  gm_decades_toast_text(gm_usb_decades_id[gm_usb_decades_i],gm_usb_decades_name[gm_usb_decades_i],gm_music->position_ms,0,cur_toast,160);
  for(i=0;i<159&&cur_toast[i]==gm_usb_dec_last_toast[i]&&cur_toast[i];i++){}
  if(cur_toast[i]!=gm_usb_dec_last_toast[i]){gm_usb_decades_toast(gm_usb_decades_i,gm_music->position_ms,0);changed=2;}}
 {int tr=gm_usb_track(now,state==GM_MUSIC_PLAYING);if(tr>changed)changed=tr;}
 return changed;}
static int gm_usb_bubble_line(void){return gm_lyr_on()&&gm_usb_lyrics&&gm_usb_line>=0&&gm_usb_line<(int)gm_usb_song.nline;}
/* Text of lyric line k (its syllables joined), without a "{translation}" part. */
static const W*gm_usb_line_text(int k,W*out,U32 cap){const KL_LINE*l=&gm_usb_song.line[k];U32 i,j,n=0;
 for(i=0;i<l->count;i++){const KL_SYL*s=&gm_usb_song.syl[l->first+i];for(j=0;j<s->len&&n+1<cap;j++){W c=gm_usb_song.pool[s->off+j];if(c=='{')goto cut;out[n++]=c;}}
cut:while(n&&out[n-1]==' ')n--;out[n]=0;return out;}
/* 1.9.8: "[mm:ss]Portuguese line {English}" - the braces part, shown small in
 * parentheses under the line. Returns 0 when the line has none. */
static int gm_usb_line_trans(int k,W*out,U32 cap){const KL_LINE*l=&gm_usb_song.line[k];U32 i,j,n=0;int in=0;
 if(cap<4)return 0;out[n++]='(';
 for(i=0;i<l->count;i++){const KL_SYL*s=&gm_usb_song.syl[l->first+i];for(j=0;j<s->len;j++){W c=gm_usb_song.pool[s->off+j];
   if(!in){if(c=='{')in=1;continue;}if(c=='}'){in=2;break;}if(n+2<cap)out[n++]=c;}if(in==2)break;}
 if(!in||n<2)return 0;out[n++]=')';out[n]=0;return 1;}
/* Accented Latin-1 letters (Portuguese ã á â à é ê í ó ô õ ú ü) fold to their base vowel. */
static W gm_usb_fold(W c){
 /* 2.0.16: a Hangul syllable folds to its medial vowel (jungseong), in order:
    a ae ya yae eo e yeo ye o wa wae oe yo u wo we wi yu eu ui i -> a e a e o e o e o a e e o u o e i u u i i */
 if(c>=0xac00&&c<=0xd7a3)return (W)"aeaeoeoeoaeeouoeiuuii"[((U32)(c-0xac00)%588u)/28u];
 c=ks_lower(c);if(c>=0xc0&&c<=0xde&&c!=0xd7)c=(W)(c+32);
 if(c>=0xe0&&c<=0xe5)return 'a';if(c>=0xe8&&c<=0xeb)return 'e';if(c>=0xec&&c<=0xef)return 'i';if((c>=0xf2&&c<=0xf6)||c==0xf8)return 'o';if(c>=0xf9&&c<=0xfc)return 'u';return c;}
static int gm_usb_vowel(W c){c=gm_usb_fold(c);return c=='a'||c=='e'||c=='i'||c=='o'||c=='u'||c=='y';}
/* 1 when c starts a new sung syllable: a vowel after a non-vowel, or any Hangul syllable block */
static int gm_usb_syllable(W c,int*in){int v=gm_usb_vowel(c),start=v&&(!*in||(c>=0xac00&&c<=0xd7a3));*in=v;return start;}
/* ---- 2.0.31 cached lyric line layout & syllable table ----
 * Built once per lyric line (every 3-5 s) instead of re-parsing strings, re-scanning
 * vowels, and calling DrawTextW(DT_CALCRECT) 30-50 times per second on CE GDI. */
#define GM_USB_WORDS 48
#define GM_USB_SYLS 64
typedef struct{unsigned short a,n;unsigned char state;} GM_USB_WORD;
typedef struct{
 int valid,line,nw,nlen,has_trans,has_next,layout_ready,layout_w,layout_maxh;
 U32 nline,first,count,start,end,groups;
 W text[200],trans[200],next_text[200];
 GM_USB_WORD w[GM_USB_WORDS];
 int fg[GM_USB_WORDS],lg[GM_USB_WORDS];
 unsigned short c_syl[200];           /* enhanced LRC: syllable index per character */
 unsigned char syl_vis[GM_USB_SYLS];  /* plain LRC: viseme for each vowel syllable */
 int size_idx,lines,sp,lh,used,tr_h;
 H font,tr_font;
 int brk[GM_USB_WORDS+1],lw[GM_USB_WORDS];
} GM_USB_LCACHE;
static GM_USB_LCACHE gm_usb_lc;
static void gm_usb_lc_reset(void){gm_usb_lc.valid=0;}
static U32 gm_usb_syl_per(const KL_LINE*l,U32 groups){
 U32 dur=l->end>l->start?l->end-l->start:2500u,max_dur=groups*480u+400u,per;
 if(dur>max_dur)dur=max_dur;
 per=(dur+groups-1u)/groups;
 if(per<45u)per=45u;if(per>550u)per=550u;
 return per;}
static int gm_usb_lc_ensure(int k){const KL_LINE*l;U32 i,j,n=0,nw=0,groups=0;int in=0;
 if(k<0||k>=(int)gm_usb_song.nline)return 0;
 l=&gm_usb_song.line[k];
 if(gm_usb_lc.valid&&gm_usb_lc.line==k&&gm_usb_lc.nline==gm_usb_song.nline&&
    gm_usb_lc.first==l->first&&gm_usb_lc.count==l->count&&gm_usb_lc.start==l->start&&gm_usb_lc.end==l->end)return 1;
 for(i=0;i<l->count;i++){const KL_SYL*s=&gm_usb_song.syl[l->first+i];
  for(j=0;j<s->len&&n<199;j++){W c=gm_usb_song.pool[s->off+j];if(c=='{')goto done;gm_usb_lc.c_syl[n]=(unsigned short)i;gm_usb_lc.text[n++]=c;}}
done:while(n&&gm_usb_lc.text[n-1]==' ')n--;gm_usb_lc.text[n]=0;
 for(i=0;i<n&&nw<GM_USB_WORDS;){while(i<n&&gm_usb_lc.text[i]==' ')i++;if(i>=n)break;
  gm_usb_lc.w[nw].a=(unsigned short)i;gm_usb_lc.w[nw].state=0;gm_usb_lc.fg[nw]=(int)groups;in=0;
  while(i<n&&gm_usb_lc.text[i]!=' '){
   if(gm_usb_syllable(gm_usb_lc.text[i],&in)){
    if(groups<GM_USB_SYLS){W v=gm_usb_fold(gm_usb_lc.text[i]);gm_usb_lc.syl_vis[groups]=(unsigned char)(v=='o'?KK_V_O:v=='u'?KK_V_U:v=='e'||v=='i'||v=='y'?KK_V_E:KK_V_A);}
    groups++;}
   i++;}
  gm_usb_lc.w[nw].n=(unsigned short)(i-gm_usb_lc.w[nw].a);
  if((int)groups>gm_usb_lc.fg[nw]){gm_usb_lc.lg[nw]=(int)groups-1;}
  else{int g=groups>0?(int)groups-1:0;gm_usb_lc.fg[nw]=g;gm_usb_lc.lg[nw]=g;}
  nw++;}
 gm_usb_lc.valid=1;gm_usb_lc.line=k;gm_usb_lc.nw=(int)nw;gm_usb_lc.nlen=(int)n;
 gm_usb_lc.nline=gm_usb_song.nline;gm_usb_lc.first=l->first;gm_usb_lc.count=l->count;gm_usb_lc.start=l->start;gm_usb_lc.end=l->end;
 gm_usb_lc.groups=groups;gm_usb_lc.layout_ready=0;
 gm_usb_lc.has_trans=gm_usb_line_trans(k,gm_usb_lc.trans,200);
 gm_usb_lc.has_next=(k+1<(int)gm_usb_song.nline);
 if(gm_usb_lc.has_next)gm_usb_line_text(k+1,gm_usb_lc.next_text,200);
 return 1;}
static void gm_usb_lc_states(U32 t){const KL_LINE*l=&gm_usb_song.line[gm_usb_lc.line];int i;
 if(l->count>1){
  for(i=0;i<gm_usb_lc.nw;i++){int a=gm_usb_lc.w[i].a,e=a+gm_usb_lc.w[i].n,j;unsigned char st=0;
   for(j=a;j<e;j++){const KL_SYL*s=&gm_usb_song.syl[l->first+gm_usb_lc.c_syl[j]];unsigned char cs=t>=s->end?2:t>=s->start?1:0;
    if(cs==1){st=1;break;}if(cs==2)st=2;}
   gm_usb_lc.w[i].state=st;}
 }else if(t<l->start){
  for(i=0;i<gm_usb_lc.nw;i++)gm_usb_lc.w[i].state=0;
 }else if(t>=l->end){
  for(i=0;i<gm_usb_lc.nw;i++)gm_usb_lc.w[i].state=2;
 }else if(!gm_usb_lc.groups){
  for(i=0;i<gm_usb_lc.nw;i++)gm_usb_lc.w[i].state=1;
 }else{U32 per=gm_usb_syl_per(l,gm_usb_lc.groups),which=(t-l->start)/per;
  for(i=0;i<gm_usb_lc.nw;i++)gm_usb_lc.w[i].state=(U32)gm_usb_lc.lg[i]<which||which>=gm_usb_lc.groups?2:(U32)gm_usb_lc.fg[i]<=which?1:0;}}
/* Mouth from the lyrics at time t. Returns 0..256 (or -1 = no lyrics now: use the audio). */
static int gm_usb_mouth(U32 now,int*viseme){U32 t,start,end,span,per,count,which,at;const W*s;int open,i,idx;const KL_LINE*l;
 if(!gm_usb_lyrics||!gm_lyr_playing(now))return -1;
 t=gm_lyr_time(now);idx=kl_line_at_ex(&gm_usb_song,t,0u,600u);if(idx<0)return 0;
 l=&gm_usb_song.line[idx];if(t<l->start||t>=l->end)return 0;   /* between lines: mouth closed */
 if(l->count>1){   /* enhanced LRC: word times are known */
  for(i=0;i<(int)l->count;i++){const KL_SYL*y=&gm_usb_song.syl[l->first+i];if(t>=y->start&&t<y->end){start=y->start;end=y->end;s=gm_usb_song.pool+y->off;goto mouth_shape_str;}}
  return 0;}
 if(!gm_usb_lc_ensure(idx))return 0;
 count=gm_usb_lc.groups;if(!count)return 0;
 per=gm_usb_syl_per(l,count);
 which=(t-l->start)/per;if(which>=count)return 0;start=l->start+which*per;end=start+per;
 *viseme=which<GM_USB_SYLS?(int)gm_usb_lc.syl_vis[which]:KK_V_A;
 goto mouth_env;
mouth_shape_str:
 {W c=0;for(i=0;s[i]&&i<8;i++)if(gm_usb_vowel(s[i])){c=gm_usb_fold(s[i]);break;}
  *viseme=c=='o'?KK_V_O:c=='u'?KK_V_U:c=='e'||c=='i'||c=='y'?KK_V_E:KK_V_A;}
mouth_env:
 /* quick open, hold, ease shut over the last third of the syllable */
 span=end>start?end-start:1;at=t-start;
 open=at<span/5?(int)(at*256/(span/5+1)):at<span*2/3?256:(int)((span-at)*256/(span/3+1));
 if(open<0)open=0;if(open>256)open=256;return open;}
/* Compatibility entry point (also exercised by validate-hangul-ui.py) backed by gm_usb_lc. */
static __attribute__((used)) int gm_usb_words(int k,U32 t,W*text,GM_USB_WORD*w){int i;
 if(!gm_usb_lc_ensure(k))return 0;
 gm_usb_lc_states(t);
 for(i=0;i<=gm_usb_lc.nlen;i++)text[i]=gm_usb_lc.text[i];
 for(i=0;i<gm_usb_lc.nw;i++)w[i]=gm_usb_lc.w[i];
 return gm_usb_lc.nw;}
/* Key that changes whenever a word changes colour (UI timer repaints on change). */
static U32 gm_usb_word_key(U32 t){int i;U32 key;
 if(!gm_usb_lc_ensure(gm_usb_line))return 0;
 gm_usb_lc_states(t);key=(U32)gm_usb_line<<16;
 for(i=0;i<gm_usb_lc.nw;i++)key+=(U32)gm_usb_lc.w[i].state*(U32)(i+1)*7u;return key;}
static int gm_usb_draw_words(H dc,int k,U32 t,int x,int y,int width,int maxh){static const int sizes[3]={22,19,16};int i,line;H old;
 if(!gm_usb_lc_ensure(k)||!gm_usb_lc.nw)return 0;
 gm_usb_lc_states(t);
 if(!gm_usb_lc.layout_ready||gm_usb_lc.layout_w!=width||gm_usb_lc.layout_maxh!=maxh){int size,lines=1,sp=6,lh;H f=0;
  for(size=0;size<3;size++){int cur=0;f=font_for(gm_usb_lc.text,gm_usb_lc.nlen,sizes[size],700);if(!f)return 0;
   sp=ks_width(dc,f,L(" "),1);if(sp<4)sp=sizes[size]/3;
   lines=1;gm_usb_lc.brk[0]=0;
   for(i=0;i<gm_usb_lc.nw;i++){int ww=ks_width(dc,f,gm_usb_lc.text+gm_usb_lc.w[i].a,gm_usb_lc.w[i].n);
    gm_usb_lc.lw[i]=ww;if(cur&&cur+sp+ww>width){gm_usb_lc.brk[lines++]=i;cur=0;}cur+=(cur?sp:0)+ww;}
   gm_usb_lc.brk[lines]=gm_usb_lc.nw;if(lines<=2||size==2)break;}
  lh=sizes[size]+6;if(lines*lh>maxh)lines=maxh/lh>0?maxh/lh:1;
  gm_usb_lc.size_idx=size;gm_usb_lc.font=f;gm_usb_lc.sp=sp;gm_usb_lc.lh=lh;gm_usb_lc.lines=lines;gm_usb_lc.used=lines*lh;
  gm_usb_lc.tr_font=0;gm_usb_lc.tr_h=0;
  if(gm_usb_lc.has_trans){gm_usb_lc.tr_font=font_for(gm_usb_lc.trans,-1,14,400);
   if(gm_usb_lc.tr_font){RECT c={0,0,width,108};old=SelectObject(dc,gm_usb_lc.tr_font);DrawTextW(dc,gm_usb_lc.trans,-1,&c,0x10|0x400);SelectObject(dc,old);gm_usb_lc.tr_h=c.bottom-c.top;}}
  gm_usb_lc.layout_w=width;gm_usb_lc.layout_maxh=maxh;gm_usb_lc.layout_ready=1;}
 if(!gm_usb_lc.font)return 0;
 old=SelectObject(dc,gm_usb_lc.font);SetBkMode(dc,1);
 for(line=0;line<gm_usb_lc.lines;line++){int a=gm_usb_lc.brk[line],b=gm_usb_lc.brk[line+1],tot=0,cx;
  for(i=a;i<b;i++)tot+=gm_usb_lc.lw[i]+(i>a?gm_usb_lc.sp:0);
  cx=x+(width-tot)/2;
  for(i=a;i<b;i++){RECT r;r.left=cx;r.top=y+line*gm_usb_lc.lh;r.right=cx+gm_usb_lc.lw[i]+4;r.bottom=r.top+gm_usb_lc.lh;
   SetTextColor(dc,gm_usb_lc.w[i].state==1?rgb(214,104,40):gm_usb_lc.w[i].state==2?rgb(29,61,99):rgb(130,150,170));
   DrawTextW(dc,gm_usb_lc.text+gm_usb_lc.w[i].a,gm_usb_lc.w[i].n,&r,0x20|0x800);cx+=gm_usb_lc.lw[i]+gm_usb_lc.sp;}}
 SelectObject(dc,old);
 return gm_usb_lc.used;}
/* The whole bubble text block: sung line, (English) under it, next line if room. */
static void gm_usb_bubble_draw(H dc,int x,int y,int width,int height){U32 t=gm_lyr_time(GetTickCount());int used,k=gm_usb_line;
 used=gm_usb_draw_words(dc,k,t,x,y,width,58);
 if(gm_usb_lc.valid&&gm_usb_lc.line==k&&gm_usb_lc.has_trans&&gm_usb_lc.tr_font){H old;RECT r={x,y+used,x+width,y+used+gm_usb_lc.tr_h+2};
  old=SelectObject(dc,gm_usb_lc.tr_font);SetBkMode(dc,1);SetTextColor(dc,rgb(72,117,171));DrawTextW(dc,gm_usb_lc.trans,-1,&r,0x11);SelectObject(dc,old);used+=gm_usb_lc.tr_h+4;}
 if(gm_usb_lc.valid&&gm_usb_lc.line==k&&gm_usb_lc.has_next&&height-used>=20)label(dc,gm_usb_lc.next_text,x,y+used,width,height-used<26?height-used:26,14,rgb(130,150,170),0);}

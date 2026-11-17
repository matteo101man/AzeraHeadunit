/* Karaoke: a local song library with search, and a sing-along page whose lyrics
 * light up syllable by syllable in time with the music.
 *
 * Songs live in a "Karaoke" folder on the USB stick (\DiskB\Karaoke) and/or on
 * the head unit's own drive (\DiskA3\Karaoke). Either one folder per song
 * (UltraStar: song.txt + the audio it names in #MP3/#AUDIO) or loose pairs
 * "Artist - Title.lrc" + "Artist - Title.mp3" (plain or enhanced LRC). Audio is
 * any format AzeraMusic.exe plays (mp3, m4a/aac, flac, wav, alac).
 * Pages: 26 library (search box, list, rescan), 27 sing, 28 search keyboard.
 * Parsing: runtime/karaoke-lyrics.c (host-tested). Playback and timing:
 * AzeraMusic.exe through music-player.c (position_ms + its heartbeat). */
#include "../runtime/karaoke-lyrics.c"
#define KS_MAX 600
typedef struct{W title[64],artist[48],lyrics[160],audio[160];} KS_ENTRY;
static KS_ENTRY ks_songs[KS_MAX];static volatile U32 ks_count,ks_scanning;static U32 ks_scanned_once;static H ks_thread;
static unsigned short ks_filter[KS_MAX];static U32 ks_nfilter,ks_top;static W ks_query[32];static U32 ks_qlen;
static KL_SONG ks_song;static int ks_ready;static U32 ks_pos_seen,ks_pos_tick;static const W*ks_note;
static unsigned char ks_file[262144];
static const W*ks_roots[2]={L("\\DiskB\\Karaoke"),L("\\DiskA3\\Karaoke")};

static W*ks_cat(W*o,const W*s){while(*s)*o++=*s++;*o=0;return o;}
static int ks_ext(const W*name,const char*ext){U32 n=0,i;while(name[n])n++;for(i=0;ext[i];i++){}if(n<=i)return 0;
 if(name[n-i-1]!='.')return 0;{U32 k;for(k=0;k<i;k++)if((name[n-i+k]|32)!=ext[k])return 0;}return 1;}
static int ks_exists(const W*p){return GetFileAttributesW(p)!=0xffffffffu;}
static W ks_lower(W c){return c>='A'&&c<='Z'?(W)(c+32):c;}
static int ks_before(const KS_ENTRY*a,const KS_ENTRY*b){U32 i;for(i=0;a->title[i]||b->title[i];i++){W x=ks_lower(a->title[i]),y=ks_lower(b->title[i]);if(x!=y)return x<y;}return 0;}
/* Read up to cap bytes of a file into ks_file; returns bytes or -1. */
static int ks_read(const W*path,U32 cap){H f=CreateFileW(path,0x80000000u,1,0,3,0x80,0);U32 got=0,total=0;
 if(f==(H)0xffffffffu)return -1;if(cap>sizeof ks_file)cap=sizeof ks_file;
 while(total<cap&&ReadFile(f,ks_file+total,cap-total,&got,0)&&got)total+=got;CloseHandle(f);return (int)total;}

/* Add one lyrics file (dir = its folder, name = file name). */
static void ks_add(const W*dir,const W*name){KS_ENTRY e;W path[260],*o;int n;U32 i;unsigned short t[64],a[48],au[128];
 if(ks_count>=KS_MAX)return;o=ks_cat(path,dir);*o++='\\';ks_cat(o,name);
 n=ks_read(path,16384);if(n<=0)return;
 for(i=0;i<sizeof e;i++)((unsigned char*)&e)[i]=0;ks_cat(e.lyrics,path);
 kl_header(ks_file,(U32)n,t,a,au,48);
 if(ks_ext(name,"txt")){                                    /* UltraStar: audio named in the header */
  if(!t[0]||!au[0])return;o=ks_cat(e.audio,dir);*o++='\\';ks_cat(o,au);}
 else{static const char*ext[]={"mp3","m4a","flac","wav","aac",0};U32 k,len=0;   /* LRC: same base name */
  while(name[len])len++;len-=4;
  for(k=0;ext[k];k++){U32 j;o=ks_cat(e.audio,dir);*o++='\\';for(j=0;j<len;j++)*o++=name[j];*o++='.';for(j=0;ext[k][j];j++)*o++=(W)ext[k][j];*o=0;if(ks_exists(e.audio))break;}
  if(!ext[k])return;
  if(!t[0]){U32 j,dash=0;for(j=0;j+2<len;j++)if(name[j]==' '&&name[j+1]=='-'&&name[j+2]==' '){dash=j;break;}   /* "Artist - Title" */
   if(dash){for(j=0;j<dash&&j<47;j++)a[j]=name[j];a[j]=0;for(j=0;dash+3+j<len&&j<63;j++)t[j]=name[dash+3+j];t[j]=0;}
   else{for(j=0;j<len&&j<63;j++)t[j]=name[j];t[j]=0;}}}
 if(!ks_exists(e.audio))return;
 for(i=0;i<63&&t[i];i++)e.title[i]=t[i];for(i=0;i<47&&a[i];i++)e.artist[i]=a[i];
 for(i=ks_count;i>0&&ks_before(&e,&ks_songs[i-1]);i--)ks_songs[i]=ks_songs[i-1];   /* keep sorted by title */
 ks_songs[i]=e;ks_count++;}
static void ks_scan_dir(const W*dir,int depth){GM_STORAGE_FIND fd;H h;W pattern[260],sub[260],*o;
 o=ks_cat(pattern,dir);ks_cat(o,L("\\*"));h=FindFirstFileW(pattern,&fd);if(h==(H)0xffffffffu)return;
 do{if(fd.name[0]=='.')continue;
  if(fd.attr&16){if(depth==0){o=ks_cat(sub,dir);*o++='\\';ks_cat(o,fd.name);ks_scan_dir(sub,1);}}
  else if(ks_ext(fd.name,"txt")||ks_ext(fd.name,"lrc"))ks_add(dir,fd.name);
 }while(ks_count<KS_MAX&&FindNextFileW(h,&fd));FindClose(h);}
static U32 ks_scan_run(void*unused){U32 r;(void)unused;ks_count=0;for(r=0;r<2;r++)ks_scan_dir(ks_roots[r],0);ks_scanning=0;return 0;}
static void ks_filter_update(void){U32 i,k;ks_nfilter=0;ks_top=0;
 for(i=0;i<ks_count;i++){int hit=!ks_qlen;
  for(k=0;!hit&&k<2;k++){const W*f=k?ks_songs[i].artist:ks_songs[i].title;U32 a,b;
   for(a=0;f[a]&&!hit;a++){for(b=0;b<ks_qlen&&f[a+b]&&ks_lower(f[a+b])==ks_lower(ks_query[b]);b++){}if(b==ks_qlen)hit=1;}}
  if(hit)ks_filter[ks_nfilter++]=(unsigned short)i;}}
static void ks_rescan(void){if(ks_scanning)return;ks_nfilter=0;ks_top=0;ks_scanning=1;ks_scanned_once=1;
 ks_thread=CreateThread(0,0,ks_scan_run,0,0,0);if(!ks_thread)ks_scanning=0;else{CloseHandle(ks_thread);ks_thread=0;}}
static void gm_karaoke_open(void){gm_page=26;if(!ks_scanned_once)ks_rescan();}
static void gm_karaoke_poll(U32 now){static U32 shown_count=0xffffffffu;(void)now;
 if(!ks_scanning&&shown_count!=ks_count){shown_count=ks_count;ks_filter_update();}}

/* ---- sing page ---- */
static void ks_play(U32 index){const KS_ENTRY*e=&ks_songs[index];int n;U32 i,now=GetTickCount();
 ks_ready=0;ks_note=0;n=ks_read(e->lyrics,sizeof ks_file);
 if(n<=0||!kl_parse(&ks_song,ks_file,(U32)n,ks_ext(e->lyrics,"txt")?KL_ULTRASTAR:KL_LRC)){ks_note=L("These lyrics could not be read.");gm_ui_sound(GM_SFX_ERROR);return;}
 for(i=0;i<63&&e->title[i];i++)ks_song.title[i]=e->title[i];ks_song.title[i]=0;for(i=0;i<47&&e->artist[i];i++)ks_song.artist[i]=e->artist[i];ks_song.artist[i]=0;
 if(!gm_music_map_open()){ks_note=L("Music player unavailable.");gm_ui_sound(GM_SFX_ERROR);return;}
 for(i=0;i<259&&e->audio[i];i++)gm_music->path[i]=e->audio[i];gm_music->path[i]=0;
 gm_music_retry_allowed();gm_music->viewer=now|1u;gm_music_active=1;gm_music_launch(now);gm_music_command(GM_MUSIC_CMD_PLAY);
 gm_runtime_source_request(GM_MODE_USB);ks_ready=1;ks_pos_seen=0xffffffffu;gm_page=27;gm_ui_sound(GM_SFX_OPEN);}
/* Song time now: the player's position, advanced by the local clock between its updates. */
static U32 ks_time(U32 now){U32 pos;if(!gm_music||!gm_music_alive(now))return 0;pos=gm_music->position_ms;
 if(pos!=ks_pos_seen){ks_pos_seen=pos;ks_pos_tick=now;}
 if(gm_music->state!=GM_MUSIC_PLAYING)return pos;return pos+((U32)(now-ks_pos_tick)>600u?600u:(U32)(now-ks_pos_tick));}
/* Width of text in a font (CE DrawTextW with DT_CALCRECT). */
static int ks_width(H dc,H f,const W*t,int n){RECT r={0,0,2000,100};W buf[200];int i;H old;if(n<=0)return 0;if(n>199)n=199;
 for(i=0;i<n;i++)buf[i]=t[i];buf[n]=0;old=SelectObject(dc,f);DrawTextW(dc,buf,n,&r,0x400|0x20|0x800);SelectObject(dc,old);return r.right-r.left;}
/* One lyric line centred at y: sung part (and the current syllable's share)
 * in the highlight colour, the rest in the base colour. */
static void ks_draw_line(H dc,int index,U32 t,int y,int size,int live){W text[200];int n=0,i,w,x,sung=0;H f;const KL_LINE*l;RECT r;
 if(index<0||(U32)index>=ks_song.nline)return;l=&ks_song.line[index];
 for(i=0;i<l->count&&n<190;i++){const KL_SYL*s=&ks_song.syl[l->first+i];int k;for(k=0;k<s->len&&n<190;k++)text[n++]=ks_song.pool[s->off+k];}
 text[n]=0;while(n&&text[n-1]==' ')n--;
 f=font(size,700);if(!f)return;w=ks_width(dc,f,text,n);
 if(w>740){DeleteObject(f);size=size*740/w;f=font(size,700);if(!f)return;w=ks_width(dc,f,text,n);}
 x=400-w/2;
 if(live){int pre=0;for(i=0;i<l->count;i++){const KL_SYL*s=&ks_song.syl[l->first+i];int p=kl_syl_progress(&ks_song,l->first+i,t);
   if(p>=256){pre+=s->len;continue;}if(p>0){int a=ks_width(dc,f,text,pre),b=ks_width(dc,f,text,pre+s->len);sung=a+(b-a)*p/256;}else sung=ks_width(dc,f,text,pre);break;}
  if(i==l->count)sung=w;}
 {H old=SelectObject(dc,f);SetBkMode(dc,1);
  r.left=x+2;r.top=y+2;r.right=x+w+2;r.bottom=y+size+12;SetTextColor(dc,rgb(29,61,99));DrawTextW(dc,text,n,&r,0x20|0x800);           /* shadow */
  r.left=x;r.top=y;r.right=x+w;r.bottom=y+size+10;SetTextColor(dc,live?rgb(255,255,255):rgb(214,232,248));DrawTextW(dc,text,n,&r,0x20|0x800);
  if(live&&sung>0){r.right=x+sung;SetTextColor(dc,rgb(255,214,92));DrawTextW(dc,text,n,&r,0x20|0x800);}   /* clipped to the sung part */
  SelectObject(dc,old);}
 DeleteObject(f);}
static void gm_karaoke_sing_draw(H dc){U32 now=GetTickCount(),t=ks_time(now),dur;int cur,bar;W line[160],*o;
 shape(dc,1,20,60,760,300,26,rgb(46,84,140),rgb(29,61,99),3);                 /* night-sky stage */
 sparkle(dc,60,90,6,rgb(255,241,170));sparkle(dc,740,100,5,rgb(255,241,170));sparkle(dc,700,320,4,rgb(255,241,170));
 o=ks_cat(line,ks_song.title);if(ks_song.artist[0]){o=ks_cat(o,L("  -  "));ks_cat(o,ks_song.artist);}
 label(dc,line,40,66,720,30,17,rgb(214,232,248),1);
 if(!ks_ready){label(dc,ks_note?ks_note:L("Loading..."),40,180,720,40,22,rgb(255,255,255),1);}
 else{cur=kl_line_at(&ks_song,t);
  if(cur<0)label(dc,L("Get ready..."),40,170,720,50,26,rgb(255,255,255),1);
  else{ks_draw_line(dc,cur,t,150,38,1);ks_draw_line(dc,cur+1,t,236,24,0);}
  if(gm_music_failed)label(dc,L("The music player closed unexpectedly. Logs were copied to the USB stick."),40,300,720,30,16,rgb(255,214,92),0);
  else if(gm_music&&gm_music->state==GM_MUSIC_ERROR)label(dc,L("The song's audio file could not be played."),40,300,720,30,16,rgb(255,214,92),0);}
 dur=gm_music&&gm_music->duration_ms?gm_music->duration_ms:ks_song.duration_ms;
 shape(dc,1,60,328,680,12,6,rgb(29,61,99),rgb(29,61,99),1);bar=dur?(int)((unsigned long long)(t>dur?dur:t)*676/dur):0;
 if(bar>4)shape(dc,1,62,330,bar,8,4,rgb(255,214,92),rgb(255,214,92),1);
 gm_puffy_button(dc,96,372,180,60,1,0);gm_action_icon(dc,GM_ICON_PREVIOUS,96,372,180,60,1);
 gm_puffy_button(dc,310,372,180,60,1,0);gm_action_icon(dc,gm_music&&gm_music->state==GM_MUSIC_PLAYING?GM_ICON_PAUSE:GM_ICON_PLAY,310,372,180,60,1);
 gm_puffy_button(dc,524,372,180,60,1,0);gm_action_icon(dc,GM_ICON_REFRESH,524,372,180,60,1);}
static void gm_karaoke_stop(void){if(gm_music_map_open())gm_music_command(GM_MUSIC_CMD_STOP);ks_ready=0;}
static void gm_karaoke_sing_tap(int x,int y){
 if(y<372||y>=432)return;
 if(x>=96&&x<276){gm_karaoke_stop();gm_page=26;gm_ui_sound(GM_SFX_BACK);}
 else if(x>=310&&x<490&&gm_music_map_open()){if(gm_music->state==GM_MUSIC_PLAYING)gm_music_command(GM_MUSIC_CMD_PAUSE);else if(gm_music->state==GM_MUSIC_PAUSED)gm_music_command(GM_MUSIC_CMD_RESUME);else gm_music_command(GM_MUSIC_CMD_PLAY);gm_ui_sound(GM_SFX_SELECT);}
 else if(x>=524&&x<704&&gm_music_map_open()){gm_music_command(GM_MUSIC_CMD_PLAY);ks_pos_seen=0xffffffffu;gm_ui_sound(GM_SFX_SELECT);}}

/* ---- library page ---- */
static void gm_karaoke_draw(H dc){U32 i;W line[200],*o;
 gm_puffy_button(dc,30,62,520,56,1,0);gm_symbol(dc,GM_ICON_LIST,40,70,40,1);
 label(dc,ks_qlen?ks_query:L("Search songs or artists"),92,62,450,56,18,ks_qlen?rgb(29,61,99):rgb(110,130,150),ks_qlen!=0);
 gm_puffy_button(dc,566,62,204,56,!ks_scanning,0);label(dc,ks_scanning?L("Scanning..."):L("Rescan"),566,62,204,56,17,rgb(29,61,99),1);
 if(!ks_nfilter){const W*msg=ks_scanning?L("Looking for songs..."):ks_count?L("No songs match your search."):
   L("No songs yet. Put a Karaoke folder on the USB stick (or \\DiskA3\\Karaoke) with UltraStar .txt or .lrc lyrics next to each song's audio.");
  shape(dc,1,30,134,740,232,20,rgb(241,251,255),rgb(72,117,171),2);label(dc,msg,50,134,700,232,18,rgb(29,61,99),0);}
 for(i=0;i<4&&ks_top+i<ks_nfilter;i++){const KS_ENTRY*e=&ks_songs[ks_filter[ks_top+i]];int y=134+(int)i*60;
  gm_puffy_button(dc,30,y,640,54,1,0);gm_aero_icon(dc,GM_AERO_KARAOKE,36,y+7,40);
  label(dc,e->title,86,y+2,570,28,17,rgb(29,61,99),1);label(dc,e->artist[0]?e->artist:L("Unknown artist"),86,y+28,570,24,13,rgb(72,117,171),0);}
 if(ks_nfilter>4){gm_puffy_button(dc,686,134,84,114,ks_top>0,0);gm_action_icon(dc,GM_ICON_UP,686,134,84,114,ks_top>0);
  gm_puffy_button(dc,686,254,84,114,ks_top+4<ks_nfilter,0);
  {POINT down[3]={{708,296},{748,296},{728,326}};icon_poly(dc,down,3,ks_top+4<ks_nfilter?rgb(72,117,171):rgb(170,185,200));}}
 o=controller_number(line,(int)ks_nfilter);o=ks_cat(o,ks_nfilter==1?L(" song"):L(" songs"));
 if(ks_qlen){o=ks_cat(o,L(" matching \""));o=ks_cat(o,ks_query);ks_cat(o,L("\""));}
 label(dc,ks_note?ks_note:line,30,374,740,26,15,rgb(29,61,99),0);}
static void gm_karaoke_tap(int x,int y){U32 row;
 if(y>=62&&y<118){if(x>=30&&x<550){gm_page=28;gm_ui_sound(GM_SFX_OPEN);}else if(x>=566&&x<770&&!ks_scanning){ks_note=0;ks_rescan();gm_ui_sound(GM_SFX_SELECT);}return;}
 if(x>=686&&x<770&&ks_nfilter>4){if(y>=134&&y<248&&ks_top>0)ks_top=ks_top>=4?ks_top-4:0;else if(y>=254&&y<368&&ks_top+4<ks_nfilter)ks_top+=4;gm_ui_sound(GM_SFX_TICK);return;}
 if(x<30||x>=670||y<134||y>=374)return;row=(U32)(y-134)/60;if((U32)(y-134)%60>=54||ks_top+row>=ks_nfilter)return;
 ks_play(ks_filter[ks_top+row]);}

/* ---- search keyboard (page 28) ---- */
static const char*ks_rows[3]={"QWERTYUIOP","ASDFGHJKL","ZXCVBNM"};
static void gm_karaoke_search_draw(H dc){int r,k;W t[2]={0,0};
 gm_puffy_button(dc,30,62,740,56,1,0);label(dc,ks_qlen?ks_query:L("Type a song or artist"),40,62,720,56,22,ks_qlen?rgb(29,61,99):rgb(110,130,150),1);
 for(r=0;r<3;r++){int n=0;while(ks_rows[r][n])n++;for(k=0;k<n;k++){int x=(800-n*72)/2+k*72;t[0]=(W)ks_rows[r][k];gm_wifi_button(dc,t,x,134+r*62,66,1);}}
 gm_wifi_button(dc,L("Space"),40,326,220,1);gm_wifi_button(dc,L("Back"),280,326,150,1);gm_wifi_button(dc,L("Clear"),450,326,150,1);gm_wifi_button(dc,L("Done"),620,326,140,1);}
static void gm_karaoke_search_tap(int x,int y){int r,k;
 if(y>=326&&y<374){if(x>=40&&x<260&&ks_qlen<30){ks_query[ks_qlen++]=' ';ks_query[ks_qlen]=0;}
  else if(x>=280&&x<430&&ks_qlen){ks_query[--ks_qlen]=0;}else if(x>=450&&x<600){ks_qlen=0;ks_query[0]=0;}
  else if(x>=620&&x<760){gm_page=26;}ks_filter_update();gm_ui_sound(GM_SFX_TICK);return;}
 for(r=0;r<3;r++){int n=0;while(ks_rows[r][n])n++;if(y<134+r*62||y>=134+r*62+54)continue;
  for(k=0;k<n;k++){int left=(800-n*72)/2+k*72;if(x>=left&&x<left+66&&ks_qlen<30){ks_query[ks_qlen++]=(W)(ks_rows[r][k]+32);ks_query[ks_qlen]=0;ks_filter_update();gm_ui_sound(GM_SFX_TICK);return;}}}}

/* Page 32: Decades offline vintage radio (Sources > Decades).
 *
 * Plays off-the-air 1970s-1990s radio recordings staged on the USB stick under
 * \DiskB\Decades\ (built with decades-radio/fetch_decades.py + build_decades_usb.py).
 * Layout mirrors the Internet radio list view (ui/radio-globe.c):
 *   - Left panel: "All regions" + countries with stations for the chosen decade,
 *     with decade filter pills (All / 70s / 80s / 90s) and a "New hour" dial shift
 *     along the bottom.
 *   - Right panel: stations for that region/decade, showing each station's live
 *     dial position. Tapping a station hands the active dial to the Home player
 *     (ui/usb-music.c gm_usb_decades_play) so Previous / Next shifts stations
 *     like a real car tuner.
 *
 * Continuous real-time + anti-repeat dial clock:
 *   live_ms = ((((fnv1a(id) + (day + rtc_epoch + shift) * PHI32) * dur) >> 32)
 *              + day_ms0 + (now_tick - boot_tick)) % dur
 *   - Within a drive (and across same-day restarts), every station advances 1:1
 *     with real time: seek away for 4 minutes and seek back -> 4 minutes later.
 *   - Across days (or RTC resets), the golden-ratio Weyl stride (PHI32 = floor(2^32/phi))
 *     spreads starting positions uniformly across the entire recording so driving
 *     at the same commute time every day never lands on the same segment twice. */
#define GM_DEC_MAX 64
#define GM_DEC_REGIONS 32
#define GM_DEC_SEG_MAX 256
#define GM_DEC_LOGO_MAX 48
#define GM_DEC_LOGO_SZ 48
#ifndef GM_DEC_HOST_TEST
#include "../assets/decades/packed.h"
#endif
typedef struct {
 char decade[8],region_code[8],id[36];
 W region_name[36],name[48],subtitle[48],rel_path[128];
 U32 duration_ms;
} GM_DEC_STATION;
typedef struct {
 char station_id[36];
 U32 start_ms,end_ms;
 W station_freq[40],location[36],date_str[28];
} GM_DEC_SEG;
typedef struct {
 char code[8];
 W name[36];
 U32 count;
} GM_DEC_REGION;

static GM_DEC_STATION gm_dec_all[GM_DEC_MAX];
static U32 gm_dec_total;
static GM_DEC_SEG gm_dec_segs[GM_DEC_SEG_MAX];
static U32 gm_dec_seg_n;
static W gm_dec_root[32];          /* \DiskB\Decades or \DiskA3\Decades */
static volatile U32 gm_dec_scan_state; /* 0 idle, 1 scanning, 2 ready, 3 missing/empty */
static H gm_dec_thread;
static U32 gm_dec_closing;

/* Filtered view state (decade: 0=All, 1=70s, 2=80s, 3=90s; region: 0=All regions, 1..n=specific) */
static int gm_dec_decade;          /* 0 All, 1 70s, 2 80s, 3 90s */
static GM_DEC_REGION gm_dec_regions[GM_DEC_REGIONS+1];
static U32 gm_dec_region_n,gm_dec_region_sel,gm_dec_region_first;
static U32 gm_dec_shown[GM_DEC_MAX];
static U32 gm_dec_shown_n,gm_dec_shown_first;
static U32 gm_dec_view_ver,gm_dec_built_ver;

/* ---- Continuous live dial clock + golden-ratio anti-repeat phase ---- */
static int gm_dec_clock_ready;
static U32 gm_dec_boot_tick,gm_dec_day,gm_dec_day_ms0,gm_dec_rtc_epoch,gm_dec_dial_shift;
typedef struct { U32 id_hash, extra_ms; } GM_DEC_OFFSET;
static GM_DEC_OFFSET gm_dec_off[GM_DEC_MAX];
static U32 gm_dec_off_n,gm_dec_rand_seed;

static U32 gm_dec_reg_get(const W*name,U32 def){H key=0;U32 type=0,size=4,v=def;
 if(!RegOpenKeyExW((H)0x80000001u,gm_clock_format_key,0,0,&key)&&key){
  if(RegQueryValueExW(key,name,0,&type,(unsigned char*)&v,&size)||type!=4||size!=4)v=def;
  RegCloseKey(key);}
 return v;}
static void gm_dec_reg_set(const W*name,U32 v){H key=0;U32 disp=0;
 if(!RegCreateKeyExW((H)0x80000001u,gm_clock_format_key,0,0,0,0,0,&key,&disp)&&key){
  RegSetValueExW(key,name,0,4,(const unsigned char*)&v,4);RegFlushKey(key);RegCloseKey(key);}}

static void gm_decades_clock_init(U32 now_tick){GM_CLOCK_TIME t;U32 last_day,last_ms,epoch;int valid;
 if(gm_dec_clock_ready)return;
 gm_dec_clock_ready=1;gm_dec_boot_tick=now_tick;
 GetLocalTime(&t);valid=gm_clock_valid(&t);
 gm_dec_day=valid?gm_clock_day_number(&t):0u;
 gm_dec_day_ms0=valid?(((U32)t.hour*3600u+(U32)t.minute*60u+(U32)t.second)*1000u+(U32)t.millisecond):0u;
 last_day=gm_dec_reg_get(L("DecadesLastDay"),0xffffffffu);
 last_ms=gm_dec_reg_get(L("DecadesLastMs"),0u);
 epoch=gm_dec_reg_get(L("DecadesRtcEpoch"),0u);
 gm_dec_dial_shift=gm_dec_reg_get(L("DecadesDialShift"),0u);
 /* If the RTC reset backwards (dead backup battery / unsynced boot at 00:00),
  * bump epoch so every reboot still lands on a fresh golden-ratio spot on the dial. */
 if(!valid||(last_day!=0xffffffffu&&(gm_dec_day<last_day||(gm_dec_day==last_day&&(gm_dec_day_ms0<=last_ms||(gm_dec_day_ms0<60000u&&last_ms<60000u)))))){
  epoch++;gm_dec_reg_set(L("DecadesRtcEpoch"),epoch);}
 gm_dec_rtc_epoch=epoch;
 if(valid){gm_dec_reg_set(L("DecadesLastDay"),gm_dec_day);gm_dec_reg_set(L("DecadesLastMs"),gm_dec_day_ms0);}}

static U32 gm_dec_fnv1a(const char*s){U32 h=2166136261u;while(*s){h^=(unsigned char)*s++;h*=16777619u;}return h;}
static U32 gm_decades_extra_ms(U32 h){U32 i;for(i=0;i<gm_dec_off_n;i++)if(gm_dec_off[i].id_hash==h)return gm_dec_off[i].extra_ms;return 0;}
static U32 gm_decades_live_ms(const char*station_id,U32 duration_ms,U32 now_tick){
 U32 h,phase;unsigned long long base,elapsed;
 if(!duration_ms)return 0;
 gm_decades_clock_init(now_tick);
 h=gm_dec_fnv1a(station_id);
 phase=h+(gm_dec_day+gm_dec_rtc_epoch+gm_dec_dial_shift)*2654435761u;
 base=((unsigned long long)phase*(unsigned long long)duration_ms)>>32;
 elapsed=(unsigned long long)gm_dec_day_ms0+(unsigned long long)(now_tick-gm_dec_boot_tick)+(unsigned long long)gm_decades_extra_ms(h);
 return (U32)((base+elapsed)%(unsigned long long)duration_ms);}
/* Skip to a fresh random point inside one station (15%..85% away from current spot),
 * keeping its continuous real-time clock moving forward from that new position. */
static U32 gm_decades_random_jump(const char*station_id,U32 duration_ms,U32 now_tick){
 U32 h,i,slot,span,min_jump,delta;
 if(!duration_ms)return 0;
 gm_decades_clock_init(now_tick);
 h=gm_dec_fnv1a(station_id);
 gm_dec_rand_seed=gm_dec_rand_seed*1664525u+1013904223u^(now_tick*2654435761u)^h;
 gm_dec_rand_seed^=gm_dec_rand_seed<<13;gm_dec_rand_seed^=gm_dec_rand_seed>>17;gm_dec_rand_seed^=gm_dec_rand_seed<<5;
 min_jump=duration_ms/6u;if(!min_jump)min_jump=1u;
 span=(duration_ms*2u)/3u;if(!span)span=1u;
 delta=(min_jump+(U32)(((unsigned long long)gm_dec_rand_seed*(unsigned long long)span)>>32))%duration_ms;
 if(!delta&&duration_ms>1u)delta=1u;
 slot=gm_dec_off_n;
 for(i=0;i<gm_dec_off_n;i++)if(gm_dec_off[i].id_hash==h){slot=i;break;}
 if(slot==gm_dec_off_n){if(gm_dec_off_n<GM_DEC_MAX){gm_dec_off[slot].id_hash=h;gm_dec_off[slot].extra_ms=0;gm_dec_off_n++;}else slot=0;}
 gm_dec_off[slot].id_hash=h;
 gm_dec_off[slot].extra_ms=(U32)(((unsigned long long)gm_dec_off[slot].extra_ms+(unsigned long long)delta)%(unsigned long long)duration_ms);
 return gm_decades_live_ms(station_id,duration_ms,now_tick);}

static void gm_decades_shift_dial(void){
 gm_decades_clock_init(GetTickCount());
 gm_dec_dial_shift++;
 gm_dec_reg_set(L("DecadesDialShift"),gm_dec_dial_shift);
 gm_toast_show(GM_TOAST_TEXT,L("Dial shifted to a new hour"),0);
 gm_ui_sound(GM_SFX_SELECT);}

/* ---- Catalog parser (UTF-8 pipe-delimited, freestanding) ---- */
static int gm_dec_cstr_eq(const char*a,const char*b){while(*a&&gn_lower(*a)==gn_lower(*b)){a++;b++;}return gn_lower(*a)==gn_lower(*b);}
static int gm_dec_wless(const W*a,const W*b){while(*a&&ks_lower(*a)==ks_lower(*b)){a++;b++;}return ks_lower(*a)<ks_lower(*b);}
static const char*gm_dec_field(const char*p,const char*end,char*out,U32 cap){U32 n=0;
 while(p<end&&*p!='|'&&*p!='\r'&&*p!='\n'){if(n+1<cap)out[n++]=*p;p++;}
 out[n]=0;if(p<end&&*p=='|')p++;return p;}
static void gm_dec_utf8_to_w(const char*s,W*out,U32 cap){U32 o=0;
 while(*s&&o+1<cap){unsigned c=(unsigned char)*s++;
  if(c>=0xe0&&s[0]&&s[1]){c=((c&15)<<12)|(((unsigned char)s[0]&63)<<6)|((unsigned char)s[1]&63);s+=2;}
  else if(c>=0xc0&&s[0]){c=((c&31)<<6)|((unsigned char)s[0]&63);s++;}
  out[o++]=(W)c;}
 out[o]=0;}
static U32 gm_dec_parse_u32(const char*s){U32 v=0;while(*s>='0'&&*s<='9'){v=v*10u+(U32)(*s-'0');s++;}return v;}
static int gm_dec_safe_rel(const char*s){U32 i;if(!s[0]||s[0]=='\\'||s[0]=='/')return 0;
 for(i=0;s[i];i++)if(s[i]=='.'&&s[i+1]=='.')return 0;return 1;}

static U32 gm_dec_parse_buf(const char*buf,U32 len){const char*p=buf,*end=buf+len;U32 n=0;
 gm_dec_seg_n=0;
 if(len>=3&&(unsigned char)p[0]==0xef&&(unsigned char)p[1]==0xbb&&(unsigned char)p[2]==0xbf)p+=3;
 while(p<end){const char*le=p;
  while(le<end&&*le!='\n'&&*le!='\r')le++;
  if(le>p&&*p!='#'){
   if(le-p>=4&&p[0]=='S'&&p[1]=='E'&&p[2]=='G'&&p[3]=='|'){
    if(gm_dec_seg_n<GM_DEC_SEG_MAX){char sid[40],s0[20],s1[20],sf[44],loc[40],dt[32];const char*q=p+4;U32 k;
     q=gm_dec_field(q,le,sid,sizeof sid);q=gm_dec_field(q,le,s0,sizeof s0);
     q=gm_dec_field(q,le,s1,sizeof s1);q=gm_dec_field(q,le,sf,sizeof sf);
     q=gm_dec_field(q,le,loc,sizeof loc);gm_dec_field(q,le,dt,sizeof dt);
     if(sid[0]&&sf[0]){GM_DEC_SEG*sg=&gm_dec_segs[gm_dec_seg_n++];
      for(k=0;k<35&&sid[k];k++)sg->station_id[k]=sid[k];sg->station_id[k]=0;
      sg->start_ms=gm_dec_parse_u32(s0);sg->end_ms=gm_dec_parse_u32(s1);
      gm_dec_utf8_to_w(sf,sg->station_freq,40);gm_dec_utf8_to_w(loc,sg->location,36);
      gm_dec_utf8_to_w(dt,sg->date_str,28);}}
   }else if(n<GM_DEC_MAX){char f0[16],f1[16],f2[48],f3[48],f4[64],f5[64],f6[20],f7[160];const char*q=p;
    q=gm_dec_field(q,le,f0,sizeof f0);q=gm_dec_field(q,le,f1,sizeof f1);
    q=gm_dec_field(q,le,f2,sizeof f2);q=gm_dec_field(q,le,f3,sizeof f3);
    q=gm_dec_field(q,le,f4,sizeof f4);q=gm_dec_field(q,le,f5,sizeof f5);
    q=gm_dec_field(q,le,f6,sizeof f6);gm_dec_field(q,le,f7,sizeof f7);
    if(f0[0]&&f1[0]&&f2[0]&&f3[0]&&f4[0]&&gm_dec_safe_rel(f7)){GM_DEC_STATION*st=&gm_dec_all[n++];U32 k;
     for(k=0;k<7&&f0[k];k++)st->decade[k]=f0[k];st->decade[k]=0;
     for(k=0;k<7&&f1[k];k++)st->region_code[k]=f1[k];st->region_code[k]=0;
     for(k=0;k<35&&f3[k];k++)st->id[k]=f3[k];st->id[k]=0;
     gm_dec_utf8_to_w(f2,st->region_name,36);gm_dec_utf8_to_w(f4,st->name,48);
     gm_dec_utf8_to_w(f5,st->subtitle,48);gm_dec_utf8_to_w(f7,st->rel_path,128);
     for(k=0;st->rel_path[k];k++)if(st->rel_path[k]=='/')st->rel_path[k]='\\';
     st->duration_ms=gm_dec_parse_u32(f6);if(!st->duration_ms)st->duration_ms=3600000u;}}}
  p=le;while(p<end&&(*p=='\r'||*p=='\n'))p++;}
 return n;}

/* ---- Native G Market decade icons (All / 70s / 80s / 90s) + async USB station logos ---- */
static U32 gm_dec_logo_px[GM_DEC_LOGO_MAX][GM_DEC_LOGO_SZ*GM_DEC_LOGO_SZ];
static volatile unsigned char gm_dec_logo_ok[GM_DEC_LOGO_MAX];
static volatile U32 gm_dec_logo_ver;
#ifndef GM_DEC_HOST_TEST
static CACHE gm_dec_icon_cache[2][4];
static CACHE gm_dec_logo_cache[GM_DEC_LOGO_MAX];
static U32 gm_dec_logo_built_ver;
static void gm_dec_icon_draw(H dc,int id,int x,int y,int size){int idx=size>=44?1:0,src=idx?64:32;CACHE*c;void*bits=0;U32 n;
 if(id<0||id>=4||size<=0||x<0||y<0||x+size>800||y+size>480)return;
 c=&gm_dec_icon_cache[idx][id];
 if(!c->dc){GM_AERO_DIB dib={40,src,src,1,32,0,0,0,0,0,0};
  c->dc=CreateCompatibleDC(dc);if(!c->dc)return;
  c->bm=CreateDIBSection(dc,&dib,0,&bits,0,0);
  if(!c->bm||!bits){if(c->bm)DeleteObject(c->bm);DeleteDC(c->dc);c->dc=c->bm=0;return;}
  for(n=0;n<(U32)(src*src);n++)((U32*)bits)[n]=gm_dec_icon_pixels[idx][id][n];
  c->old=SelectObject(c->dc,c->bm);}
 AlphaBlend(dc,x,y,size,size,c->dc,0,0,src,src,0x01ff0000u);}
static void gm_decades_release_logos(void){U32 i;for(i=0;i<GM_DEC_LOGO_MAX;i++)cache_free(&gm_dec_logo_cache[i]);}
static void gm_decades_release_art(void){int i,j;for(i=0;i<2;i++)for(j=0;j<4;j++)cache_free(&gm_dec_icon_cache[i][j]);gm_decades_release_logos();}
static int gm_decades_draw_logo_idx(H dc,U32 idx,int x,int y,int size){CACHE*c;void*bits=0;U32 n;
 if(gm_dec_logo_built_ver!=gm_dec_logo_ver){gm_decades_release_logos();gm_dec_logo_built_ver=gm_dec_logo_ver;}
 if(idx>=GM_DEC_LOGO_MAX||!gm_dec_logo_ok[idx]||size<=0||x<0||y<0||x+size>800||y+size>480)return 0;
 c=&gm_dec_logo_cache[idx];
 if(!c->dc){GM_AERO_DIB dib={40,GM_DEC_LOGO_SZ,GM_DEC_LOGO_SZ,1,32,0,0,0,0,0,0};
  c->dc=CreateCompatibleDC(dc);if(!c->dc)return 0;
  c->bm=CreateDIBSection(dc,&dib,0,&bits,0,0);
  if(!c->bm||!bits){if(c->bm)DeleteObject(c->bm);DeleteDC(c->dc);c->dc=c->bm=0;return 0;}
  for(n=0;n<(U32)(GM_DEC_LOGO_SZ*GM_DEC_LOGO_SZ);n++)((U32*)bits)[n]=gm_dec_logo_px[idx][n];
  c->old=SelectObject(c->dc,c->bm);}
 AlphaBlend(dc,x,y,size,size,c->dc,0,0,GM_DEC_LOGO_SZ,GM_DEC_LOGO_SZ,0x01ff0000u);
 return 1;}
#else
static void gm_dec_icon_draw(H dc,int id,int x,int y,int size){(void)dc;(void)id;(void)x;(void)y;(void)size;}
static void gm_decades_release_art(void){}
static int gm_decades_draw_logo_idx(H dc,U32 idx,int x,int y,int size){(void)dc;(void)x;(void)y;(void)size;return idx<GM_DEC_LOGO_MAX&&gm_dec_logo_ok[idx];}
#endif
static U32 gm_decades_station_index(const char*station_id){U32 i;
 for(i=0;i<gm_dec_total;i++)if(gm_dec_cstr_eq(gm_dec_all[i].id,station_id))return i+1u;
 return 0;}
static int gm_dec_decade_icon_of(const char*dec){
 if(!dec)return 0;
 if(dec[0]=='7')return 1;
 if(dec[0]=='8')return 2;
 if(dec[0]=='9')return 3;
 return 0;}

/* ---- Async USB catalog + station logo loader (never blocks UI thread) ---- */
static char gm_dec_filebuf[65536];
static U32 gm_dec_scan_run(void*unused){static const W*roots[2]={L("\\DiskB\\Decades"),L("\\DiskA3\\Decades")};U32 r,got=0,i;
 (void)unused;
 for(i=0;i<GM_DEC_LOGO_MAX;i++)gm_dec_logo_ok[i]=0;
 for(r=0;r<2;r++){W path[120];H h;ks_cat(ks_cat(path,roots[r]),L("\\catalog.txt"));
  h=CreateFileW(path,0x80000000u,1,0,3,0x80,0);
  if(h==(H)0xffffffffu)continue;
  if(ReadFile(h,gm_dec_filebuf,sizeof gm_dec_filebuf-1,&got,0)&&got>0){CloseHandle(h);
   gm_dec_filebuf[got]=0;ks_cat(gm_dec_root,roots[r]);
   gm_dec_total=gm_dec_parse_buf(gm_dec_filebuf,got);
   /* Pre-load compact 48x48 premultiplied BGRA station logos (9 KB each) on worker thread */
   for(i=0;i<gm_dec_total&&i<GM_DEC_LOGO_MAX;i++){W lp[160],*o;U32 k,lgot=0;H lh;
    o=ks_cat(ks_cat(lp,gm_dec_root),L("\\logos\\"));
    for(k=0;gm_dec_all[i].id[k]&&o-lp<148;k++)*o++=(W)(unsigned char)gm_dec_all[i].id[k];
    ks_cat(o,L(".argb"));
    lh=CreateFileW(lp,0x80000000u,1,0,3,0x80,0);
    if(lh!=(H)0xffffffffu){
     if(ReadFile(lh,gm_dec_logo_px[i],GM_DEC_LOGO_SZ*GM_DEC_LOGO_SZ*4u,&lgot,0)&&lgot==GM_DEC_LOGO_SZ*GM_DEC_LOGO_SZ*4u)
      gm_dec_logo_ok[i]=1;
     CloseHandle(lh);}}
   gm_dec_logo_ver++;
   gm_dec_scan_state=gm_dec_total?2u:3u;return 0;}
  CloseHandle(h);}
 gm_dec_total=0;gm_dec_root[0]=0;gm_dec_logo_ver++;gm_dec_scan_state=3u;return 0;}

static void gm_decades_start_scan(void){H t;
 if(gm_dec_thread||gm_dec_closing)return;
 gm_dec_scan_state=1u;
 t=CreateThread(0,0,gm_dec_scan_run,0,0,0);
 if(t)gm_dec_thread=t;else gm_dec_scan_state=3u;}

static void gm_decades_open(void){
 gm_decades_clock_init(GetTickCount());
 if(gm_dec_scan_state==0||gm_dec_scan_state==3u)gm_decades_start_scan();
 else gm_dec_view_ver++;}

static int gm_decades_poll(void){
 if(!gm_dec_thread)return 0;
 if(WaitForSingleObject(gm_dec_thread,0)!=0)return 0;
 CloseHandle(gm_dec_thread);gm_dec_thread=0;
 gm_dec_view_ver++;
 return 1;}
static void gm_decades_close(void){GM_CLOCK_TIME t;
 gm_dec_closing=1;
 if(gm_dec_clock_ready){GetLocalTime(&t);if(gm_clock_valid(&t)){
  gm_dec_reg_set(L("DecadesLastDay"),gm_clock_day_number(&t));
  gm_dec_reg_set(L("DecadesLastMs"),((U32)t.hour*3600u+(U32)t.minute*60u+(U32)t.second)*1000u+(U32)t.millisecond);}}}
static int gm_decades_drained(void){return !gm_dec_thread;}

/* ---- Filtered region + station list ---- */
static const char*const gm_dec_dec_codes[4]={"","70s","80s","90s"};
static const W*const gm_dec_dec_labels[4]={L("All"),L("70s"),L("80s"),L("90s")};

static int gm_dec_match_decade(const GM_DEC_STATION*st){
 if(gm_dec_decade<=0||gm_dec_decade>3)return 1;
 return gm_dec_cstr_eq(st->decade,gm_dec_dec_codes[gm_dec_decade]);}

static void gm_dec_rebuild_stations(void){U32 i;gm_dec_shown_n=0;
 for(i=0;i<gm_dec_total;i++){const GM_DEC_STATION*st=&gm_dec_all[i];
  if(!gm_dec_match_decade(st))continue;
  if(gm_dec_region_sel>0&&gm_dec_region_sel<gm_dec_region_n){
   if(!gm_dec_cstr_eq(st->region_code,gm_dec_regions[gm_dec_region_sel].code))continue;}
  gm_dec_shown[gm_dec_shown_n++]=i;}
 if(gm_dec_shown_first>=gm_dec_shown_n)gm_dec_shown_first=0;}

static void gm_dec_rebuild_view(void){U32 i,j,tot=0;char prev_code[8]={0};
 if(gm_dec_region_sel>0&&gm_dec_region_sel<gm_dec_region_n){
  for(i=0;i<7&&gm_dec_regions[gm_dec_region_sel].code[i];i++)prev_code[i]=gm_dec_regions[gm_dec_region_sel].code[i];}
 gm_dec_region_n=0;
 for(i=0;i<gm_dec_total;i++)if(gm_dec_match_decade(&gm_dec_all[i]))tot++;
 if(tot){
  gm_dec_regions[0].code[0]=0;controller_copy(gm_dec_regions[0].name,L("All regions"));gm_dec_regions[0].count=tot;
  gm_dec_region_n=1;
  for(i=0;i<gm_dec_total;i++){const GM_DEC_STATION*st=&gm_dec_all[i];U32 found=0;
   if(!gm_dec_match_decade(st))continue;
   for(j=1;j<gm_dec_region_n;j++)if(gm_dec_cstr_eq(gm_dec_regions[j].code,st->region_code)){gm_dec_regions[j].count++;found=1;break;}
   if(!found&&gm_dec_region_n<=GM_DEC_REGIONS){GM_DEC_REGION r;U32 k;
    for(k=0;k<7&&st->region_code[k];k++)r.code[k]=st->region_code[k];r.code[k]=0;
    controller_copy(r.name,st->region_name);r.count=1;
    for(j=gm_dec_region_n;j>1&&gm_dec_wless(r.name,gm_dec_regions[j-1].name);j--)gm_dec_regions[j]=gm_dec_regions[j-1];
    gm_dec_regions[j]=r;gm_dec_region_n++;}}}
 gm_dec_region_sel=0;
 if(prev_code[0])for(j=1;j<gm_dec_region_n;j++)if(gm_dec_cstr_eq(gm_dec_regions[j].code,prev_code)){gm_dec_region_sel=j;break;}
 if(gm_dec_region_first>=gm_dec_region_n)gm_dec_region_first=0;
 gm_dec_rebuild_stations();
 gm_dec_built_ver=gm_dec_view_ver;}

/* ---- Tune a station and hand the active dial to the Home page ---- */
static char gm_dec_last_saved[64];
static int gm_dec_autostart_done,gm_dec_boot_set,gm_dec_ready_set,gm_dec_probe_set,gm_dec_fmt_pending;
static U32 gm_dec_boot_t0,gm_dec_ready_since,gm_dec_last_probe,gm_dec_usb_retry_at;

static void gm_decades_cancel_autostart(void){gm_dec_autostart_done=1;gm_dec_usb_retry_at=0;gm_dec_fmt_pending=0;}

/* Persist "<station_id>|<decade>|<region_code>\r\n" to \DiskA3\GMarket\decades-last.txt
 * (survives WinCE cold boots) + hash in registry, skipping redundant writes. */
static void gm_decades_save_last(const char*station_id){W path[280];char b[64];U32 n=0,i,w=0;const char*rc="";H f;
 if(!station_id||!station_id[0])return;
 if(gm_dec_region_sel>0&&gm_dec_region_sel<gm_dec_region_n)rc=gm_dec_regions[gm_dec_region_sel].code;
 for(i=0;station_id[i]&&n<38;i++)b[n++]=station_id[i];
 b[n++]='|';b[n++]=(char)('0'+(gm_dec_decade>=0&&gm_dec_decade<=3?gm_dec_decade:0));b[n++]='|';
 for(i=0;rc[i]&&n<58;i++)b[n++]=rc[i];
 b[n++]='\r';b[n++]='\n';b[n]=0;
 for(i=0;i<=n&&gm_dec_last_saved[i]==b[i];i++){}
 if(i>n)return;
 for(i=0;i<=n;i++)gm_dec_last_saved[i]=b[i];
 gm_dec_reg_set(L("DecadesLastHash"),gm_dec_fnv1a(station_id));
 if(!gm_boot_sibling(path,L("decades-last.txt")))return;
 f=CreateFileW(path,0x40000000u,0,0,2,0x80,0);if(f==(H)0xffffffffu)return;
 WriteFile(f,b,n,&w,0);CloseHandle(f);}

static int gm_decades_load_last(char*out_id,int*out_dec,char*out_reg,U32*out_hash){
 W path[280];char b[64];U32 got=0,i;H f;
 out_id[0]=0;*out_dec=0;out_reg[0]=0;*out_hash=gm_dec_reg_get(L("DecadesLastHash"),0u);
 if(gm_boot_sibling(path,L("decades-last.txt"))){
  f=CreateFileW(path,0x80000000u,1,0,3,0x80,0);
  if(f!=(H)0xffffffffu){
   for(i=0;i<sizeof b;i++)b[i]=0;
   if(ReadFile(f,b,60,&got,0)&&got>0){const char*p=b,*end=b+got;char dec_s[8];
    p=gm_dec_field(p,end,out_id,36);p=gm_dec_field(p,end,dec_s,sizeof dec_s);gm_dec_field(p,end,out_reg,8);
    if(dec_s[0]>='0'&&dec_s[0]<='3')*out_dec=dec_s[0]-'0';}
   CloseHandle(f);}}
 return out_id[0]!=0||*out_hash!=0u;}

static void gm_decades_tune(U32 shown_idx){U32 k,at=0;
 gm_dec_autostart_done=1;gm_dec_fmt_pending=0;
 if(shown_idx>=gm_dec_shown_n||!gm_dec_root[0])return;
 gm_usb_folder[0]=0;gm_usb_radio=0;
 for(k=0;k<gm_dec_shown_n&&k<GM_USB_DECADES_MAX;k++){const GM_DEC_STATION*st=&gm_dec_all[gm_dec_shown[k]];W*o;U32 j;
  o=ks_cat(gm_usb_decades_path[k],gm_dec_root);*o++='\\';ks_cat(o,st->rel_path);
  /* Toast banner: "80s US - Z100 100.3 FM New York" */
  o=gm_usb_decades_name[k];
  for(j=0;st->decade[j]&&o-gm_usb_decades_name[k]<44;j++)*o++=(W)(unsigned char)st->decade[j];
  *o++=' ';
  for(j=0;st->region_code[j]&&o-gm_usb_decades_name[k]<44;j++)*o++=(W)(unsigned char)st->region_code[j];
  if(o-gm_usb_decades_name[k]<42){*o++=' ';*o++='-';*o++=' ';}
  for(j=0;st->name[j]&&o-gm_usb_decades_name[k]<47;j++)*o++=st->name[j];
  *o=0;
  for(j=0;j<35&&st->id[j];j++)gm_usb_decades_id[k][j]=st->id[j];gm_usb_decades_id[k][j]=0;
  gm_usb_decades_dur[k]=st->duration_ms;
  if(k==shown_idx)at=k;}
 gm_usb_decades_n=k;if(!k)return;
 gm_usb_decades_play(at);gm_page=0;bt_menu_open=0;
 {W line[120],*o=controller_copy(line,L("Decades radio: "));controller_copy(o,gm_usb_decades_name[at]);logline(line);}}

/* Auto-start the previously selected Decades station on startup once the USB
 * stick's catalog is mounted and the car's UComH Media link is ready. */
static int gm_decades_autostart_apply(void){
 char want_id[36],want_reg[8];int want_dec=0,keep_page=gm_page;U32 want_hash=0,i,pick=0xffffffffu;
 if(!gm_dec_total||!gm_dec_root[0])return 0;
 gm_decades_load_last(want_id,&want_dec,want_reg,&want_hash);
 gm_dec_decade=(want_dec>=0&&want_dec<=3)?want_dec:0;
 gm_dec_region_sel=0;gm_dec_rebuild_view();
 if(want_reg[0]){for(i=1;i<gm_dec_region_n;i++)if(gm_dec_cstr_eq(gm_dec_regions[i].code,want_reg)){gm_dec_region_sel=i;gm_dec_rebuild_stations();break;}}
 for(i=0;i<gm_dec_shown_n;i++){const GM_DEC_STATION*st=&gm_dec_all[gm_dec_shown[i]];
  if((want_id[0]&&gm_dec_cstr_eq(st->id,want_id))||(!want_id[0]&&want_hash&&gm_dec_fnv1a(st->id)==want_hash)){pick=i;break;}}
 if(pick==0xffffffffu&&(gm_dec_decade!=0||gm_dec_region_sel!=0)){
  gm_dec_decade=0;gm_dec_region_sel=0;gm_dec_rebuild_view();
  for(i=0;i<gm_dec_shown_n;i++){const GM_DEC_STATION*st=&gm_dec_all[gm_dec_shown[i]];
   if((want_id[0]&&gm_dec_cstr_eq(st->id,want_id))||(!want_id[0]&&want_hash&&gm_dec_fnv1a(st->id)==want_hash)){pick=i;break;}}}
 if(pick==0xffffffffu)pick=0u;
 if(pick>=gm_dec_shown_n)return 0;
 gm_decades_tune(pick);
 gm_page=keep_page;
 return 1;}

#ifndef GM_DEC_HOST_TEST
/* Home FM-T pill: resume previous Decades station (or toggle pause/resume if active). */
static void gm_decades_home_tap(void){
 if(gm_usb_is_decades()){
  int resume=gm_music->state==GM_MUSIC_PAUSED;
  gm_music_command(resume?GM_MUSIC_CMD_RESUME:GM_MUSIC_CMD_PAUSE);
  selected=2;
  controller_status=resume?L("Decades radio"):L("FM-T paused");
  return;}
 if(gm_usb_on())gm_usb_leave();
 if(gm_usb_decades_n>0){
  gm_decades_cancel_autostart();
  gm_usb_decades_play(gm_usb_decades_i<gm_usb_decades_n?gm_usb_decades_i:0u);
  return;}
 if(gm_dec_scan_state==2u&&gm_dec_total>0){
  gm_decades_cancel_autostart();
  gm_decades_autostart_apply();
  return;}
 gm_decades_clock_init(GetTickCount());
 gm_dec_fmt_pending=1;gm_dec_autostart_done=1;
 if(gm_dec_scan_state==0u||gm_dec_scan_state==3u)gm_decades_start_scan();
 controller_status=L("Opening FM-T...");}
#endif

static int gm_decades_autostart_poll(U32 now){
 if(gm_dec_usb_retry_at&&(int)(now-gm_dec_usb_retry_at)>=0){U32 src=0,auth=0,wr=0;gm_dec_usb_retry_at=0;
  if(gm_usb_is_decades()){gm_runtime_source(&src,&auth,&wr);if(src!=0xadu)gm_runtime_source_request(GM_MODE_USB);}}
 if(gm_dec_fmt_pending){
  if(gm_dec_scan_state==2u&&gm_dec_total>0){
   gm_dec_fmt_pending=0;
   if(gm_decades_autostart_apply()&&gm_media_mode)gm_dec_usb_retry_at=(now+1200u)|1u;
   return 1;}
  if(gm_dec_scan_state==3u||(gm_dec_scan_state==2u&&!gm_dec_total)){
   gm_dec_fmt_pending=0;
#ifndef GM_DEC_HOST_TEST
   controller_status=L("No FM-T stations found on USB.");gm_ui_sound(GM_SFX_ERROR);
#endif
   return 1;}}
 if(gm_dec_autostart_done)return 0;
 if(!gm_dec_boot_set){gm_dec_boot_set=1;gm_dec_boot_t0=now;}
 if((U32)(now-gm_dec_boot_t0)>25000u){gm_dec_autostart_done=1;return 0;}
 if(!gm_media_mode||gm_runtime_media_phase()==GM_UM_READY){if(!gm_dec_ready_set){gm_dec_ready_set=1;gm_dec_ready_since=now;}}
 else gm_dec_ready_set=0;
 if((gm_dec_scan_state==0u||gm_dec_scan_state==3u)&&(!gm_dec_probe_set||(U32)(now-gm_dec_last_probe)>=1000u)){
  gm_dec_probe_set=1;gm_dec_last_probe=now;
  if(GetFileAttributesW(L("\\DiskB\\Decades\\catalog.txt"))!=0xffffffffu||GetFileAttributesW(L("\\DiskA3\\Decades\\catalog.txt"))!=0xffffffffu)
   gm_decades_start_scan();}
 if(gm_dec_scan_state==2u&&gm_dec_total>0&&(!gm_media_mode||(gm_dec_ready_set&&(U32)(now-gm_dec_ready_since)>=450u))){
  gm_dec_autostart_done=1;
  if(gm_decades_autostart_apply()){if(gm_media_mode)gm_dec_usb_retry_at=(now+1200u)|1u;return 1;}}
 return 0;}

static W*gm_dec_fmt_time(W*o,U32 ms){U32 s=ms/1000u,h=s/3600u,m=(s/60u)%60u,sec=s%60u;
 if(h){o=controller_number(o,(int)h);*o++=':';*o++=(W)('0'+m/10u);*o++=(W)('0'+m%10u);}
 else o=controller_number(o,(int)m);
 *o++=':';*o++=(W)('0'+sec/10u);*o++=(W)('0'+sec%10u);*o=0;return o;}
static W*gm_dec_cat_lim(W*o,W*end,const W*s){while(*s&&o+1<end)*o++=*s++;*o=0;return o;}
/* Format a 2-line tuner toast for the exact broadcast segment playing at pos_ms:
 *   Line 1: "<Station Freq>  -  <Location>"   (e.g. "Z100 100.3 FM  -  New York, NY")
 *   Line 2: "<Date / Year>" (plus "  @ H:MM:SS" when show_time is set). */
static void gm_decades_toast_text(const char*station_id,const W*fallback_name,U32 pos_ms,int show_time,W*out,U32 cap){
 const GM_DEC_SEG*hit=0,*first=0;U32 i;W*o=out,*end=out+cap;
 if(!cap)return;out[0]=0;
 for(i=0;i<gm_dec_seg_n;i++){const GM_DEC_SEG*sg=&gm_dec_segs[i];
  if(!gm_dec_cstr_eq(sg->station_id,station_id))continue;
  if(!first)first=sg;
  if(pos_ms>=sg->start_ms&&pos_ms<=sg->end_ms){hit=sg;break;}
  if(pos_ms>=sg->start_ms)hit=sg;}
 if(!hit)hit=first;
 if(hit){
  o=gm_dec_cat_lim(o,end,hit->station_freq);
  if(hit->location[0]){o=gm_dec_cat_lim(o,end,L("  -  "));o=gm_dec_cat_lim(o,end,hit->location);}
  o=gm_dec_cat_lim(o,end,L("\n"));
  if(hit->date_str[0])o=gm_dec_cat_lim(o,end,hit->date_str);
  if(show_time){W tb[20];gm_dec_fmt_time(tb,pos_ms);o=gm_dec_cat_lim(o,end,hit->date_str[0]?L("  @ "):L("@ "));gm_dec_cat_lim(o,end,tb);}
  return;}
 /* Fallback when a station has no SEG lines in catalog.txt */
 {const GM_DEC_STATION*st=0;
  for(i=0;i<gm_dec_total;i++)if(gm_dec_cstr_eq(gm_dec_all[i].id,station_id)){st=&gm_dec_all[i];break;}
  if(st){
   o=gm_dec_cat_lim(o,end,st->name);
   if(st->region_name[0]){o=gm_dec_cat_lim(o,end,L("  -  "));o=gm_dec_cat_lim(o,end,st->region_name);}
   o=gm_dec_cat_lim(o,end,L("\n"));
   o=gm_dec_cat_lim(o,end,st->subtitle);
   if(show_time){W tb[20];gm_dec_fmt_time(tb,pos_ms);o=gm_dec_cat_lim(o,end,st->subtitle[0]?L("  @ "):L("@ "));gm_dec_cat_lim(o,end,tb);}
  }else{
   o=gm_dec_cat_lim(o,end,fallback_name?fallback_name:L("Decades radio"));
   if(show_time){W tb[20];gm_dec_fmt_time(tb,pos_ms);o=gm_dec_cat_lim(o,end,L("\n@ "));gm_dec_cat_lim(o,end,tb);}}}}
/* Extract a compact frequency label like "100.3 FM" or "610 AM" from a wide string. Returns 1 if found. */
static int gm_dec_extract_freq(const W*s,W*out,U32 cap){U32 i,j;
 if(!s||cap<6)return 0;
 for(i=0;s[i];i++){
  if((s[i]=='F'||s[i]=='f'||s[i]=='A'||s[i]=='a')&&(s[i+1]=='M'||s[i+1]=='m')&&(s[i+2]==0||s[i+2]==' '||s[i+2]==')'||s[i+2]=='/')){
   U32 end_num=i,start_num;
   while(end_num>0&&s[end_num-1]==' ')end_num--;
   start_num=end_num;
   while(start_num>0&&((s[start_num-1]>='0'&&s[start_num-1]<='9')||s[start_num-1]=='.'))start_num--;
   if(start_num<end_num&&s[start_num]>='0'&&s[start_num]<='9'){U32 o=0;
    for(j=start_num;j<end_num&&o+4<cap;j++)out[o++]=s[j];
    out[o++]=' ';out[o++]=(s[i]=='A'||s[i]=='a')?'A':'F';out[o++]='M';out[o]=0;
    return 1;}}}
 return 0;}
/* Frequency text shown in big wobbly letters above K.K. Slider on Home. */
static void gm_decades_home_freq(const char*station_id,const W*fallback_name,U32 pos_ms,W*out,U32 cap){
 const GM_DEC_SEG*hit=0,*first=0;const GM_DEC_STATION*st=0;U32 i;
 if(!cap)return;out[0]=0;
 for(i=0;i<gm_dec_seg_n;i++){const GM_DEC_SEG*sg=&gm_dec_segs[i];
  if(!gm_dec_cstr_eq(sg->station_id,station_id))continue;
  if(!first)first=sg;
  if(pos_ms>=sg->start_ms&&pos_ms<=sg->end_ms){hit=sg;break;}
  if(pos_ms>=sg->start_ms)hit=sg;}
 if(!hit)hit=first;
 if(hit&&gm_dec_extract_freq(hit->station_freq,out,cap))return;
 for(i=0;i<gm_dec_total;i++)if(gm_dec_cstr_eq(gm_dec_all[i].id,station_id)){st=&gm_dec_all[i];break;}
 if(st&&gm_dec_extract_freq(st->name,out,cap))return;
 if(fallback_name&&gm_dec_extract_freq(fallback_name,out,cap))return;
 if(st){gm_dec_cat_lim(out,out+cap,st->name);return;}
 gm_dec_cat_lim(out,out+cap,fallback_name?fallback_name:L("Decades"));}

/* ---- Page 32 rendering & touch (mirrors ui/radio-globe.c list view, cleanly above GM_NAV_TOP=424) ---- */
#define GM_DEC_LROWS 5
#define GM_DEC_RROWS 5
static void gm_decades_draw(H dc){U32 i,now=GetTickCount();W t[120],*o;
 if(gm_dec_built_ver!=gm_dec_view_ver)gm_dec_rebuild_view();
 /* Left panel: regions (y=62..322, 5 rows x 48px) */
 shape(dc,1,GM_RL_X-4,62,GM_RL_W+8,260,20,GM_KK_CREAM,GM_KK_INK,3);
 if(gm_dec_scan_state==1u){
  label(dc,L("Reading Decades catalog from USB..."),GM_RL_X,170,GM_RL_W,30,16,GM_KK_TAN,1);
 }else if(!gm_dec_total){
  label(dc,L("No Decades stations found"),GM_RL_X,126,GM_RL_W,30,18,GM_KK_BROWN,1);
  gm_chat_text(dc,L("Run decades-radio scripts on PC to load \\DiskB\\Decades\\catalog.txt and MP3s onto your USB stick, then tap Refresh."),GM_RL_X+22,162,GM_RL_W-44,90,15,400,GM_KK_TAN,0x11);
 }else if(!gm_dec_region_n){
  label(dc,L("No stations in this decade yet."),GM_RL_X,170,GM_RL_W,30,16,GM_KK_TAN,1);
 }else for(i=0;i<GM_DEC_LROWS&&gm_dec_region_first+i<gm_dec_region_n;i++){
  U32 idx=gm_dec_region_first+i;int y=70+(int)i*48,sel=idx==gm_dec_region_sel;
  shape(dc,1,GM_RL_X+4,y,GM_RL_W-8,44,14,sel?rgb(255,232,190):rgb(255,252,240),sel?GM_KK_BROWN:GM_KK_TAN,sel?3:2);
  gm_chat_text(dc,gm_dec_regions[idx].name,GM_RL_X+16,y+9,GM_RL_W-132,26,16,700,GM_KK_BROWN,0x24|0x8000);
  o=controller_number(t,(int)gm_dec_regions[idx].count);controller_copy(o,gm_dec_regions[idx].count==1?L(" station"):L(" stations"));
  label(dc,t,GM_RL_X+GM_RL_W-118,y,108,44,13,GM_KK_TAN,0);}
 {int less=gm_dec_region_first>0,more=gm_dec_region_first+GM_DEC_LROWS<gm_dec_region_n;
  gm_puffy_button(dc,GM_RL_X,328,100,38,less,0);label(dc,L("Previous"),GM_RL_X,328,100,38,14,less?rgb(29,61,99):rgb(140,160,175),1);
  gm_puffy_button(dc,GM_RL_X+110,328,100,38,more,0);label(dc,L("Next"),GM_RL_X+110,328,100,38,14,more?rgb(29,61,99):rgb(140,160,175),1);
  if(gm_dec_region_n>GM_DEC_LROWS){o=controller_number(t,(int)(gm_dec_region_first/GM_DEC_LROWS+1));o=controller_copy(o,L(" / "));controller_number(o,(int)((gm_dec_region_n+GM_DEC_LROWS-1)/GM_DEC_LROWS));
   label(dc,t,GM_RL_X+214,328,104,38,15,GM_KK_TAN,0);}
  gm_puffy_button(dc,GM_RL_X+324,328,100,38,gm_dec_scan_state!=1u,0);label(dc,L("Refresh"),GM_RL_X+324,328,100,38,14,rgb(29,61,99),1);}
 /* Bottom row on left (y=372..414): Native G Market icon decade pills (All / 70s / 80s / 90s) + New hour shift */
 for(i=0;i<4;i++){int bx=GM_RL_X+(int)i*78;
  gm_puffy_button(dc,bx,372,74,42,1,gm_dec_decade==(int)i);
  gm_dec_icon_draw(dc,(int)i,bx+6,378,26);
  label(dc,gm_dec_dec_labels[i],bx+32,372,38,42,14,rgb(29,61,99),1);}
 gm_puffy_button(dc,GM_RL_X+314,372,110,42,gm_dec_total>0,0);
 gm_symbol(dc,GM_ICON_REFRESH,GM_RL_X+322,383,18,gm_dec_total>0);
 label(dc,L("New hour"),GM_RL_X+340,372,80,42,13,gm_dec_total?rgb(29,61,99):rgb(140,160,175),1);

 /* Right panel: stations (y=62..322, 5 rows x 44px) */
 shape(dc,1,GM_GLOBE_PX,62,GM_GLOBE_PW,260,20,GM_KK_CREAM,GM_KK_INK,3);
 if(!gm_dec_region_n){
  gm_dec_icon_draw(dc,0,GM_GLOBE_PX+GM_GLOBE_PW/2-28,74,56);
  label(dc,L("Decades radio"),GM_GLOBE_PX,134,GM_GLOBE_PW,30,20,GM_KK_BROWN,1);
  gm_chat_text(dc,L("Offline 70s-90s radio recordings from your USB stick. Stations keep advancing in real time while you flip the dial."),GM_GLOBE_PX+18,170,GM_GLOBE_PW-36,110,15,400,GM_KK_TAN,0x11);
 }else{
  gm_dec_icon_draw(dc,gm_dec_decade,GM_GLOBE_PX+14,67,24);
  o=controller_copy(t,gm_dec_regions[gm_dec_region_sel].name);
  if(gm_dec_decade>0){o=controller_copy(o,L(" ("));o=controller_copy(o,gm_dec_dec_labels[gm_dec_decade]);controller_copy(o,L(")"));}
  gm_chat_text(dc,t,GM_GLOBE_PX+44,68,GM_GLOBE_PW-56,26,17,700,GM_KK_BROWN,0x24|0x8000);
  for(i=0;i<GM_DEC_RROWS&&gm_dec_shown_first+i<gm_dec_shown_n;i++){
   U32 st_idx=gm_dec_shown[gm_dec_shown_first+i];
   const GM_DEC_STATION*st=&gm_dec_all[st_idx];
   int y=98+(int)i*44,show_badge=gm_dec_decade==0,tw=GM_GLOBE_PW-(show_badge?92:68);
   U32 live=gm_decades_live_ms(st->id,st->duration_ms,now);
   shape(dc,1,GM_GLOBE_PX+10,y,GM_GLOBE_PW-20,40,14,rgb(255,252,240),GM_KK_TAN,2);
   if(!gm_decades_draw_logo_idx(dc,st_idx,GM_GLOBE_PX+14,y+3,34))
    gm_dec_icon_draw(dc,gm_dec_decade_icon_of(st->decade),GM_GLOBE_PX+16,y+5,30);
   gm_chat_text(dc,st->name,GM_GLOBE_PX+54,y+1,tw,22,14,700,GM_KK_BROWN,0x24|0x8000);
   o=controller_copy(t,st->subtitle);o=controller_copy(o,L("  @ "));gm_dec_fmt_time(o,live);
   gm_chat_text(dc,t,GM_GLOBE_PX+54,y+20,tw,18,12,400,GM_KK_TAN,0x24|0x8000);
   if(show_badge)gm_dec_icon_draw(dc,gm_dec_decade_icon_of(st->decade),GM_GLOBE_PX+GM_GLOBE_PW-36,y+10,20);}}
 {int less=gm_dec_shown_first>0,more=gm_dec_shown_first+GM_DEC_RROWS<gm_dec_shown_n;
  gm_puffy_button(dc,GM_GLOBE_PX,328,100,38,less,0);label(dc,L("Previous"),GM_GLOBE_PX,328,100,38,14,less?rgb(29,61,99):rgb(140,160,175),1);
  gm_puffy_button(dc,GM_GLOBE_PX+110,328,100,38,more,0);label(dc,L("Next"),GM_GLOBE_PX+110,328,100,38,14,more?rgb(29,61,99):rgb(140,160,175),1);
  if(gm_dec_shown_n>GM_DEC_RROWS){o=controller_number(t,(int)(gm_dec_shown_first/GM_DEC_RROWS+1));o=controller_copy(o,L(" / "));controller_number(o,(int)((gm_dec_shown_n+GM_DEC_RROWS-1)/GM_DEC_RROWS));
   label(dc,t,GM_GLOBE_PX+214,328,110,38,15,GM_KK_TAN,0);}}
 label(dc,L("Seek flips stations; Tune / File jumps randomly."),GM_GLOBE_PX,376,GM_GLOBE_PW,34,13,GM_KK_TAN,0);}

static void gm_decades_tap(int x,int y){
 if(gm_dec_built_ver!=gm_dec_view_ver)gm_dec_rebuild_view();
 /* Left panel: region rows, paging, Refresh, decade pills, New hour */
 if(x<GM_RL_X+GM_RL_W){
  if(y>=70&&y<70+GM_DEC_LROWS*48&&(y-70)%48<44){U32 k=gm_dec_region_first+(U32)((y-70)/48);
   if(k<gm_dec_region_n){gm_dec_region_sel=k;gm_dec_shown_first=0;gm_dec_rebuild_stations();gm_ui_sound(GM_SFX_SELECT);}return;}
  if(y>=328&&y<366){
   if(x>=GM_RL_X&&x<GM_RL_X+100&&gm_dec_region_first){gm_dec_region_first=gm_dec_region_first>=GM_DEC_LROWS?gm_dec_region_first-GM_DEC_LROWS:0;gm_ui_sound(GM_SFX_TICK);}
   else if(x>=GM_RL_X+110&&x<GM_RL_X+210&&gm_dec_region_first+GM_DEC_LROWS<gm_dec_region_n){gm_dec_region_first+=GM_DEC_LROWS;gm_ui_sound(GM_SFX_TICK);}
   else if(x>=GM_RL_X+324&&x<GM_RL_X+424&&gm_dec_scan_state!=1u){gm_decades_start_scan();gm_ui_sound(GM_SFX_SELECT);}
   return;}
  if(y>=372&&y<414){
   if(x>=GM_RL_X+312&&x<GM_RL_X+424&&gm_dec_total){gm_decades_shift_dial();return;}
   if(x>=GM_RL_X&&x<GM_RL_X+312){int d=(x-GM_RL_X)/78;if(d>=0&&d<4&&(x-GM_RL_X)%78<74){gm_dec_decade=d;gm_dec_region_first=0;gm_dec_shown_first=0;gm_dec_view_ver++;gm_ui_sound(GM_SFX_TICK);}}
   return;}
  return;}
 /* Right panel: paging and station play */
 if(y>=328&&y<366){
  if(x>=GM_GLOBE_PX&&x<GM_GLOBE_PX+100&&gm_dec_shown_first){gm_dec_shown_first-=GM_DEC_RROWS;gm_ui_sound(GM_SFX_TICK);}
  else if(x>=GM_GLOBE_PX+110&&x<GM_GLOBE_PX+210&&gm_dec_shown_first+GM_DEC_RROWS<gm_dec_shown_n){gm_dec_shown_first+=GM_DEC_RROWS;gm_ui_sound(GM_SFX_TICK);}
  return;}
 if(gm_dec_shown_n&&x>=GM_GLOBE_PX+10&&x<GM_GLOBE_PX+GM_GLOBE_PW-10&&y>=98&&y<98+GM_DEC_RROWS*44&&(y-98)%44<40){
  U32 i=gm_dec_shown_first+(U32)((y-98)/44);if(i<gm_dec_shown_n)gm_decades_tune(i);}}

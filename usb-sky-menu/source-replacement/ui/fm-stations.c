/* Offline Augusta, GA / CSRA FM Radio Station Directory, Genre Filter & Icon Renderer.
 * Zero network / Wi-Fi dependency. Strictly freestanding C99 for ARMv4T WinCE. */
#include "../assets/fm-stations/packed.h"

/* K.K. warm cream/ink palette (self-contained; does not depend on radio-globe.c order). */
#define GM_FM_CREAM rgb(251,247,229)
#define GM_FM_CARD  rgb(255,252,240)
#define GM_FM_SEL   rgb(255,232,190)
#define GM_FM_INK   rgb(41,36,34)
#define GM_FM_BROWN rgb(94,50,27)
#define GM_FM_TAN   rgb(119,86,58)

static int gm_fm_text(H dc,const W *t,int x,int y,int w,int h,int size,int weight,U32 color,U32 flags){
 RECT r;H f=font_for(t,-1,size,weight),old;
 if(!f||!t)return 0;
 old=SelectObject(dc,f);SetBkMode(dc,1);SetTextColor(dc,color);
 r.left=x;r.top=y;r.right=x+w;r.bottom=y+h;
 DrawTextW(dc,t,-1,&r,flags);SelectObject(dc,old);
 return r.bottom-r.top;
}

static W *gm_fm_cat_lim(W *o,W *end,const W *s){
 while(*s&&o+1<end)*o++=*s++;
 *o=0;return o;
}

/* Format 10 kHz frequency as "99.5" (or "99.55" if a half-step is ever present). */
static W *gm_fm_format_freq(W *out,U32 freq_10khz){
 if(!freq_10khz)return controller_copy(out,L("--.-"));
 out=controller_number(out,(int)(freq_10khz/100u));
 *out++='.';
 *out++=(W)('0'+(freq_10khz%100u)/10u);
 if(freq_10khz%10u)*out++=(W)('0'+freq_10khz%10u);
 *out=0;return out;
}

static W *gm_fm_format_freq_fm(W *out,U32 freq_10khz){
 out=gm_fm_format_freq(out,freq_10khz);
 return controller_copy(out,L(" FM"));
}

static int gm_fm_is_fm_band(U32 band){
 return band==0x81u||band==0x82u;
}

/* Match an Augusta, GA FM station by 10 kHz frequency (exact or within +/-50 kHz).
 * Returns index 0..GM_FM_STATION_COUNT-1, or -1 if between stations. */
static int gm_fm_find_station(U32 freq_10khz){
 int i,best=-1;U32 best_diff=6u;
 if(freq_10khz<8700u||freq_10khz>10900u)return -1;
 for(i=0;i<GM_FM_STATION_COUNT;i++){
  U32 f=gm_fm_stations[i].freq_10khz;
  U32 diff=f>freq_10khz?f-freq_10khz:freq_10khz-f;
  if(diff==0u)return i;
  if(diff<best_diff){best_diff=diff;best=i;}
 }
 return best;
}

static int gm_fm_find_for_band(U32 band,U32 freq_10khz){
 if(!gm_fm_is_fm_band(band))return -1;
 return gm_fm_find_station(freq_10khz);
}

static const GM_FM_STATION *gm_fm_station(int idx){
 if(idx<0||idx>=GM_FM_STATION_COUNT)return 0;
 return &gm_fm_stations[idx];
}

static U32 gm_fm_genre_count(int genre_id){
 int i;U32 n=0;
 if(genre_id<=0)return GM_FM_STATION_COUNT;
 for(i=0;i<GM_FM_STATION_COUNT;i++)
  if((int)gm_fm_stations[i].genre_id==genre_id)n++;
 return n;
}

static U32 gm_fm_filter_genre(int genre_id,unsigned char *out_idx,U32 cap){
 int i;U32 n=0;
 for(i=0;i<GM_FM_STATION_COUNT&&n<cap;i++){
  if(genre_id<=0||(int)gm_fm_stations[i].genre_id==genre_id)
   out_idx[n++]=(unsigned char)i;
 }
 return n;
}

/* Draw a colored genre pill badge (rounded rect with crisp white text). */
static void gm_fm_draw_genre_pill(H dc,int genre_id,int x,int y,int w,int h,int short_lbl){
 U32 col;const W *txt;
 if(genre_id<0||genre_id>=GM_FM_GENRE_COUNT)genre_id=0;
 col=gm_fm_genres[genre_id].color;
 txt=short_lbl?gm_fm_genres[genre_id].short_name:gm_fm_genres[genre_id].full_name;
 shape(dc,1,x,y,w,h,h,col,GM_FM_INK,1);
 gm_fm_text(dc,txt,x+6,y,w-12,h,h>=24?13:11,700,rgb(255,255,255),0x25|0x8000);
}

/* ---- Cached 32-bit premultiplied BGRA DIBSection icon renderer (AlphaBlend) ---- */
static CACHE gm_fm_icon_cache[GM_FM_ICON_COUNT];

static void gm_fm_release_art(void){
 int i;
 for(i=0;i<GM_FM_ICON_COUNT;i++)cache_free(&gm_fm_icon_cache[i]);
}

static int gm_fm_draw_icon(H dc,int idx,int x,int y,int size){
 CACHE *c;void *bits=0;
 if(size<=0||x<0||y<0||x+size>800||y+size>480)return 0;
 if(idx<0||idx>=GM_FM_ICON_COUNT)idx=GM_FM_ICON_GENERIC;
 c=&gm_fm_icon_cache[idx];
 if(!c->dc){
  GM_AERO_DIB dib={40,GM_FM_ICON_SZ,GM_FM_ICON_SZ,1,32,0,0,0,0,0,0};
  const U32 *pal=gm_fm_pal_pool+gm_fm_pal_off[idx];
  const unsigned char *src=gm_fm_rle_pool+gm_fm_rle_off[idx];
  U32 len=gm_fm_rle_len[idx],pos=0,out=0,total=GM_FM_ICON_SZ*GM_FM_ICON_SZ;
  U32 *dst;
  c->dc=CreateCompatibleDC(dc);if(!c->dc)return 0;
  c->bm=CreateDIBSection(dc,&dib,0,&bits,0,0);
  if(!c->bm||!bits){if(c->bm)DeleteObject(c->bm);DeleteDC(c->dc);c->dc=c->bm=0;return 0;}
  dst=(U32*)bits;
  while(pos<len&&out<total){
   unsigned char b=src[pos++];
   if(b>=128u){
    U32 cnt=(U32)b-126u;
    unsigned char vi=pos<len?src[pos++]:0u;
    U32 px=pal[vi];
    while(cnt--&&out<total)dst[out++]=px;
   }else{
    dst[out++]=pal[b];
   }
  }
  while(out<total)dst[out++]=0u;
  c->old=SelectObject(c->dc,c->bm);
 }
 AlphaBlend(dc,x,y,size,size,c->dc,0,0,GM_FM_ICON_SZ,GM_FM_ICON_SZ,0x01ff0000u);
 return 1;
}

/* ---- Home Screen & Toast Integration Helpers ---- */

/* Returns matched Augusta FM station index (0..29) if FM is currently active, else -1. */
static int gm_fm_active_station_idx(void){
 if(gm_usb_on())return -1;
 if(controller_active_source!=1||controller_frequency<=0)return -1;
 if(controller_band>=0&&!gm_fm_is_fm_band((U32)controller_band))return -1;
 return gm_fm_find_station((U32)controller_frequency);
}

/* Returns 1-based icon id (1..30) for Home screen logo placement, or 0 when none. */
static U32 gm_fm_home_logo_idx(void){
 int idx=gm_fm_active_station_idx();
 return idx>=0?(U32)(idx+1):0u;
}

/* Returns station title when an Augusta FM station is active, else 0. */
static const W *gm_fm_home_title(void){
 int idx=gm_fm_active_station_idx();
 return idx>=0?gm_fm_stations[idx].title:0;
}

/* Format 2-line toast banner for an Augusta FM station:
 *   Line 1: "99.5 FM  -  Kicks 99"
 *   Line 2: "WKXC-FM  -  Country  -  Aiken, SC" */
static void gm_fm_toast_text(int idx,U32 band,U32 freq_10khz,W *out,U32 cap){
 const GM_FM_STATION *st=gm_fm_station(idx);
 W *o=out,*end=out+cap;W fb[20];
 if(!cap)return;
 out[0]=0;
 gm_fm_format_freq_fm(fb,st?st->freq_10khz:freq_10khz);
 (void)band;
 if(st){
  o=gm_fm_cat_lim(o,end,fb);
  o=gm_fm_cat_lim(o,end,L("  -  "));
  o=gm_fm_cat_lim(o,end,st->title);
  o=gm_fm_cat_lim(o,end,L("\n"));
  o=gm_fm_cat_lim(o,end,st->callsign);
  o=gm_fm_cat_lim(o,end,L("  -  "));
  o=gm_fm_cat_lim(o,end,gm_fm_genres[st->genre_id].full_name);
  o=gm_fm_cat_lim(o,end,L("  -  "));
  gm_fm_cat_lim(o,end,st->city);
 }else{
  gm_fm_cat_lim(o,end,fb);
 }
}

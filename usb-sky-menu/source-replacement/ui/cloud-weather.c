/* Home-screen weather (GET /weather, at most every 15 min; ui/cloud.c).
 *
 * The free strip under the clock is x 646..790. Its upper part (y 84..218) is
 * shared with the animated source title and the lyrics bubble, so the box sits
 * below them: x 646..790, y 222..330, clear of K.K. (x 280..520), his note
 * effects (x 200..600) and the clouds (y >= 338). Nothing else animates there,
 * so gm_home_partial (scene.c) only redraws it when the weather changes or
 * goes stale: one backdrop restore, the box, one dirty rectangle.
 * No box at all until a reading arrives, or once it is more than 3 h old. */
#ifndef GM_CLOUD_WEATHER_C
#define GM_CLOUD_WEATHER_C
#define GM_WX_X 646
#define GM_WX_Y 222
#define GM_WX_W 144
#define GM_WX_H 108
#define GM_WX_STALE_MS 10800000u
typedef struct{W city[32],text[32];int temp_f,temp_c,hi_f,lo_f,rain,code;U32 updated,valid;} GM_WEATHER;
static GM_WEATHER gm_wx;static U32 gm_wx_seq,gm_wx_tick;   /* UI copy, set by ui/cloud.c */
enum{GM_WX_CLEAR,GM_WX_CLOUDY,GM_WX_FOG,GM_WX_RAIN,GM_WX_SNOW,GM_WX_STORM};
/* WMO weather interpretation codes -> picture */
static int gm_wx_kind(int code){
 if(code<=1)return GM_WX_CLEAR;if(code<=3)return GM_WX_CLOUDY;if(code==45||code==48)return GM_WX_FOG;
 if((code>=71&&code<=77)||code==85||code==86)return GM_WX_SNOW;if(code>=95)return GM_WX_STORM;
 return GM_WX_RAIN;}
static int gm_wx_shown(U32 now){return gm_wx.valid&&(U32)(now-gm_wx_tick)<GM_WX_STALE_MS;}
/* Changes whenever the box must be redrawn. */
static U32 gm_wx_key(U32 now){return gm_wx_shown(now)?gm_wx_seq*2u+1u:0u;}
static W*gm_wx_temp(W*o,int t){if(t<0){*o++='-';t=-t;}o=controller_number(o,t);*o++=0xb0;*o=0;return o;}
/* The three text lines: big temperature, "H 80° L 61°  20%", and the city. */
static void gm_wx_lines(const GM_WEATHER*w,W*big,W*mid,W*city){W*o;U32 i;
 gm_wx_temp(big,w->temp_f);o=controller_copy(mid,L("H "));o=gm_wx_temp(o,w->hi_f);o=controller_copy(o,L(" L "));o=gm_wx_temp(o,w->lo_f);
 if(w->rain>0){o=controller_copy(o,L("  "));o=controller_number(o,w->rain>100?100:w->rain);controller_copy(o,L("%"));}
 for(i=0;i<31&&w->city[i];i++)city[i]=w->city[i];city[i]=0;}
static U32 gm_wx_draws;
static void home_weather(H dc){W big[16],mid[40],city[32];int x=GM_WX_X,y=GM_WX_Y,k;
 if(!gm_wx_shown(GetTickCount()))return;gm_wx_draws++;
 gm_wx_lines(&gm_wx,big,mid,city);k=gm_wx_kind(gm_wx.code);
 shape(dc,1,x,y,GM_WX_W,GM_WX_H,18,rgb(241,251,255),rgb(72,117,171),2);
 /* picture, 44 px, left */
 if(k==GM_WX_CLEAR)gm_symbol(dc,GM_ICON_SUN,x+6,y+6,44,1);
 else{if(k==GM_WX_CLOUDY)shape(dc,2,x+26,y+6,22,22,0,rgb(255,214,102),rgb(240,180,60),1);   /* sun behind the cloud */
  cloud(dc,x+6,y+14,13,k==GM_WX_STORM?rgb(150,160,178):rgb(196,212,228));
  if(k==GM_WX_RAIN||k==GM_WX_STORM){int i;for(i=0;i<3;i++)shape(dc,0,x+12+i*10,y+36,3,9,0,rgb(72,140,210),rgb(72,140,210),1);}
  if(k==GM_WX_SNOW){int i;for(i=0;i<3;i++)shape(dc,2,x+11+i*10,y+37,6,6,0,rgb(255,255,255),rgb(140,170,200),1);}
  if(k==GM_WX_STORM)shape(dc,0,x+22,y+34,5,12,0,rgb(255,200,40),rgb(255,200,40),1);
  if(k==GM_WX_FOG){shape(dc,0,x+8,y+38,38,3,0,rgb(170,185,200),rgb(170,185,200),1);shape(dc,0,x+12,y+44,30,3,0,rgb(170,185,200),rgb(170,185,200),1);}}
 label(dc,big,x+50,y+4,GM_WX_W-54,44,30,rgb(29,61,99),1);
 label(dc,gm_wx.text,x+4,y+50,GM_WX_W-8,20,14,rgb(29,61,99),1);
 label(dc,mid,x+4,y+70,GM_WX_W-8,18,13,rgb(72,117,171),0);
 label(dc,city,x+4,y+88,GM_WX_W-8,18,12,rgb(110,130,150),0);}
/* gm_home_partial (scene.c): redraw the box when its key changed. Returns 1 and
 * fills *r when it did. backdrop is the cached sky the box sits on. */
static U32 gm_home_weather_key=0xffffffffu;
static int gm_wx_partial(H surface,H backdrop_dc,U32 now,RECT*r){U32 key=gm_wx_key(now);
 if(key==gm_home_weather_key)return 0;gm_home_weather_key=key;
 BitBlt(surface,GM_WX_X,GM_WX_Y,GM_WX_W+2,GM_WX_H+2,backdrop_dc,GM_WX_X,GM_WX_Y,0x00cc0020);home_weather(surface);
 r->left=GM_WX_X;r->top=GM_WX_Y;r->right=GM_WX_X+GM_WX_W+2;r->bottom=GM_WX_Y+GM_WX_H+2;return 1;}
#endif

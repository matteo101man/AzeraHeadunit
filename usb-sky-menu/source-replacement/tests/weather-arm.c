/* ARM harness for ui/cloud-weather.c (validate-weather-ui.py): every drawing
 * call of the home weather box and its partial-update hook is recorded by
 * fixtures, then checked against the free strip and the redraw rules. */
typedef unsigned int U32;typedef unsigned short W;typedef void*H;
typedef struct{int left,top,right,bottom;} RECT;
#define L(s) ((const W*)L##s)
enum{GM_ICON_SUN=27};
static U32 now_tick;static U32 GetTickCount(void){return now_tick;}
static U32 rgb(int r,int g,int b){return (U32)(r|(g<<8)|(b<<16));}
typedef struct{int x0,y0,x1,y1;} BOX;static BOX boxes[64];static int nbox,blits;static RECT blit;
static W texts[8][48];static int ntext;
static void rec(int x,int y,int w,int h){if(nbox<64){boxes[nbox].x0=x;boxes[nbox].y0=y;boxes[nbox].x1=x+w;boxes[nbox].y1=y+h;nbox++;}}
static void shape(H dc,int kind,int x,int y,int w,int h,int radius,U32 c,U32 o,int width){(void)dc;(void)kind;(void)radius;(void)c;(void)o;(void)width;rec(x,y,w,h);}
static void label(H dc,const W*t,int x,int y,int w,int h,int size,U32 c,int bold){int i;(void)dc;(void)size;(void)c;(void)bold;rec(x,y,w,h);if(ntext<8){for(i=0;i<47&&t[i];i++)texts[ntext][i]=t[i];texts[ntext][i]=0;ntext++;}}
static void cloud(H dc,int x,int y,int size,U32 c){(void)dc;(void)c;rec(x,y,size*3+size*4/3-size/3+size,size*3/2+size/5+size/3);}   /* generous: covers all three ellipses */
static void gm_symbol(H dc,int kind,int x,int y,int size,int en){(void)dc;(void)kind;(void)en;rec(x,y,size,size);}
static int BitBlt(H d,int x,int y,int w,int h,H s,int sx,int sy,U32 rop){(void)d;(void)s;(void)rop;blits++;blit.left=x;blit.top=y;blit.right=x+w;blit.bottom=y+h;return sx==x&&sy==y;}
static W*controller_copy(W*p,const W*s){while((*p++=*s++)){}return p-1;}
static W*controller_number(W*p,int n){W t[12];int i=0;do{t[i++]=(W)('0'+n%10);n/=10;}while(n);while(i)*p++=t[--i];*p=0;return p;}
#include "../ui/cloud-weather.c"
static U32 checks;
#define CHECK(x) do{checks++;if(!(x))return __LINE__;}while(0)
static int wsame(const W*a,const W*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static void reset(void){nbox=0;blits=0;ntext=0;}
/* All drawing inside x 646..790, y 222..330: right of K.K. (280..520) and his notes (200..600),
 * below the title / lyrics bubble (y < 219) and the clock (y < 53), above the clouds (y >= 338). */
static int inside(void){int i;for(i=0;i<nbox;i++)if(boxes[i].x0<646||boxes[i].x1>792||boxes[i].y0<222||boxes[i].y1>332)return 0;return 1;}
static void set(int f,int hi,int lo,int rain,int code){static const W city[]={'A','u','s','t','i','n',0},text[]={'P','a','r','t','l','y',' ','c','l','o','u','d','y',0};int i;
 for(i=0;city[i];i++)gm_wx.city[i]=city[i];gm_wx.city[i]=0;for(i=0;text[i];i++)gm_wx.text[i]=text[i];gm_wx.text[i]=0;
 gm_wx.temp_f=f;gm_wx.hi_f=hi;gm_wx.lo_f=lo;gm_wx.rain=rain;gm_wx.code=code;gm_wx.valid=1;gm_wx_seq++;gm_wx_tick=now_tick;}
U32 Run(void){RECT r;int codes[]={0,1,2,3,45,48,51,61,65,71,77,80,85,95,99},i;
 now_tick=1000000;
 /* no reading yet: nothing drawn; the full paint records the key, so no partial redraw either */
 reset();home_weather(0);CHECK(nbox==0);gm_home_weather_key=gm_wx_key(now_tick);reset();CHECK(!gm_wx_partial(0,0,now_tick,&r)&&!blits);
 /* first reading: one restore of exactly the box, the box drawn inside the strip, one dirty rect */
 set(72,80,61,20,2);reset();CHECK(gm_wx_partial(0,0,now_tick,&r)==1);
 CHECK(blits==1&&blit.left==646&&blit.top==222&&blit.right==792&&blit.bottom==332);
 CHECK(r.left==646&&r.top==222&&r.right==792&&r.bottom==332);
 CHECK(nbox>=5&&inside());
 CHECK(ntext==4&&wsame(texts[0],L("72\x00b0"))&&wsame(texts[2],L("H 80\x00b0 L 61\x00b0  20%"))&&wsame(texts[3],L("Austin"))&&wsame(texts[1],L("Partly cloudy")));
 /* nothing changed: no redraw at all (60 animation frames) */
 for(i=0;i<60;i++){now_tick+=20;reset();CHECK(!gm_wx_partial(0,0,now_tick,&r)&&!blits&&!nbox);}
 /* a new reading redraws once */
 set(-5,2,-9,0,73);reset();CHECK(gm_wx_partial(0,0,now_tick,&r)==1&&inside());CHECK(wsame(texts[0],L("-5\x00b0"))&&wsame(texts[2],L("H 2\x00b0 L -9\x00b0")));
 reset();CHECK(!gm_wx_partial(0,0,now_tick+1,&r));
 /* 3 h old: the box is removed (restore only), then left alone */
 now_tick+=GM_WX_STALE_MS;reset();CHECK(gm_wx_partial(0,0,now_tick,&r)==1&&blits==1&&nbox==0);reset();CHECK(!gm_wx_partial(0,0,now_tick+100,&r));
 /* every picture stays inside the box */
 for(i=0;i<(int)(sizeof codes/sizeof codes[0]);i++){set(99,105,80,100,codes[i]);reset();home_weather(0);CHECK(nbox>=5&&inside());}
 CHECK(gm_wx_kind(0)==GM_WX_CLEAR&&gm_wx_kind(2)==GM_WX_CLOUDY&&gm_wx_kind(45)==GM_WX_FOG&&gm_wx_kind(61)==GM_WX_RAIN&&gm_wx_kind(73)==GM_WX_SNOW&&gm_wx_kind(95)==GM_WX_STORM&&gm_wx_kind(81)==GM_WX_RAIN);
 /* rain 100% and 3-digit temperatures fit the same lines */
 set(105,110,99,100,0);reset();home_weather(0);CHECK(wsame(texts[0],L("105\x00b0"))&&wsame(texts[2],L("H 110\x00b0 L 99\x00b0  100%")));
 return 0;}
U32 Count(void){return checks;}

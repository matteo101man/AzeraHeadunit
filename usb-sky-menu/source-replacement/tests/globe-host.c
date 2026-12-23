/* Host check of ui/radio-globe.c's renderer and hit-testing (validate-radio-globe.py).
 * The page's real code is compiled for the PC with stand-ins for the UI calls; it
 * renders views to PPM files and checks taps and projections against known places. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned int U32;typedef void*H;typedef unsigned short W;
#define L(s) ((const W*)u##s)
#define GM_RADIO_MAX 40
#define GM_STATIONS_MAX 100
#define GM_COUNTRY_MAX 220
typedef struct{W name[48],genre[24];char url[200];short lat10,lon10;} GM_STATION;
typedef struct{char cc[3];unsigned char pad;U32 count;} GM_RCOUNTRY;
enum{GM_SFX_TICK=1,GM_SFX_SELECT,GM_SFX_ERROR};enum{GM_ICON_PLAY=1};
static GM_RCOUNTRY gm_country_list[GM_COUNTRY_MAX];static GM_STATION gm_station_list[GM_STATIONS_MAX];
static U32 gm_country_count,gm_country_at,gm_station_count,gm_station_total,gm_station_seq,gm_ask_stations_offset;static int gm_country_status,gm_station_status;static char gm_station_of[3];
static U32 gm_ask_countries;static char gm_ask_stations[3];static const W*controller_status;static U32 fake_tick=1000;
static void*VirtualAlloc(void*a,U32 n,U32 t,U32 p){(void)a;(void)t;(void)p;return calloc(1,n);}
static unsigned short*dib;
static H CreateDIBSection(H dc,const void*bi,U32 u,void**bits,H s,U32 o){(void)dc;(void)u;(void)s;(void)o;int w=((const int*)bi)[1],h=-((const int*)bi)[2];dib=calloc((size_t)w*h,2);*bits=dib;return (H)1;}
static H CreateCompatibleDC(H dc){(void)dc;return (H)2;}static int DeleteObject(H o){(void)o;return 1;}static int DeleteDC(H d){(void)d;return 1;}
static H SelectObject(H d,H o){(void)d;return o;}
/* copying the screen into the globe's DIB: a sky gradient like the page behind it */
static int BitBlt(H a,int b,int c,int d,int e,H f,int g,int h,U32 i){int x,y;(void)b;(void)c;(void)f;(void)g;(void)i;
 if(a==(H)2&&dib)for(y=0;y<e;y++)for(x=0;x<d;x++){int sy=h+y,r=150+sy/6,gg=200+sy/10,bl=245;dib[y*d+x]=(unsigned short)(((r>>3)<<11)|((gg>>2)<<5)|(bl>>3));}
 return 1;}
static U32 GetTickCount(void){return fake_tick;}
static U32 rgb(int r,int g,int b){return (U32)(r|g<<8|b<<16);}
typedef struct{int x,y;} POINT;static void icon_poly(H dc,POINT*p,int n,U32 c){(void)dc;(void)p;(void)n;(void)c;}
static void shape(H dc,int k,int x,int y,int w,int h,int r,U32 c,U32 o,int ww){(void)dc;(void)k;(void)x;(void)y;(void)w;(void)h;(void)r;(void)c;(void)o;(void)ww;}
static void label(H dc,const W*t,int x,int y,int w,int h,int s,U32 c,int b){(void)dc;(void)t;(void)x;(void)y;(void)w;(void)h;(void)s;(void)c;(void)b;}
static int gm_chat_text(H dc,const W*t,int x,int y,int w,int h,int s,int wt,U32 c,U32 f){(void)dc;(void)t;(void)x;(void)y;(void)w;(void)s;(void)wt;(void)c;(void)f;return h;}
static void gm_symbol(H dc,int k,int x,int y,int s,int e){(void)dc;(void)k;(void)x;(void)y;(void)s;(void)e;}
static void gm_puffy_button(H dc,int x,int y,int w,int h,int e,int s){(void)dc;(void)x;(void)y;(void)w;(void)h;(void)e;(void)s;}
static W*controller_copy(W*o,const W*i){while(*i)*o++=*i++;*o=0;return o;}static W*controller_number(W*o,int v){*o++=(W)('0'+v%10);*o=0;return o;}
static int gm_cloud_online(void){return 1;}static void gm_ui_sound(U32 s){(void)s;}static void gm_usb_leave(void){}
static W played[260];static void logline(const W*t){(void)t;}
/* 2.0.17: a station is handed to the home source (usb-music.c) with its country's list */
#define GM_USB_RADIO_MAX 100
static char gm_usb_radio_url[GM_USB_RADIO_MAX][200];static W gm_usb_radio_name[GM_USB_RADIO_MAX][48];static U32 gm_usb_radio_n,gm_usb_radio_at;static int gm_page=29,bt_menu_open;
static void gn_copy(void*d,const void*s,U32 n){memcpy(d,s,n);}
static char gn_lower(char c){return c>='A'&&c<='Z'?(char)(c+32):c;}
static void gm_usb_radio_play(U32 k){U32 i;gm_usb_radio_at=k;for(i=0;i<259&&gm_usb_radio_url[k][i];i++)played[i]=(W)(unsigned char)gm_usb_radio_url[k][i];played[i]=0;}
/* registry stand-ins (clock-format.c in the car build): the list view setting */
static U32 reg_value,reg_has;static const W*gm_clock_format_key=L("Software\\GMarketStandalone\\v1");
static int RegOpenKeyExW(H k,const W*n,U32 a,U32 b,H*out){(void)k;(void)n;(void)a;(void)b;*out=(H)7;return 0;}
static int RegQueryValueExW(H k,const W*n,U32*r,U32*type,unsigned char*v,U32*size){(void)k;(void)n;(void)r;if(!reg_has)return 2;*type=4;*size=4;memcpy(v,&reg_value,4);return 0;}
static int RegCreateKeyExW(H k,const W*n,U32 a,W*c,U32 o,U32 s,void*sa,H*out,U32*d){(void)k;(void)n;(void)a;(void)c;(void)o;(void)s;(void)sa;(void)d;*out=(H)7;return 0;}
static int RegSetValueExW(H k,const W*n,U32 r,U32 type,const unsigned char*v,U32 size){(void)k;(void)n;(void)r;(void)type;(void)size;memcpy(&reg_value,v,4);reg_has=1;return 0;}
static int RegFlushKey(H k){(void)k;return 0;}static int RegCloseKey(H k){(void)k;return 0;}
#include "../ui/radio-globe.c"

static int fails;
#define CHECK(c,...) do{if(!(c)){fails++;printf("FAIL %s:%d ",__FILE__,__LINE__);printf(__VA_ARGS__);printf("\n");}else printf("ok   " #c "\n");}while(0)
static void save(const char*name){FILE*f=fopen(name,"wb");int i;fprintf(f,"P6 %d %d 255\n",GM_GLOBE_D,GM_GLOBE_D);
 for(i=0;i<GM_GLOBE_D*GM_GLOBE_D;i++){unsigned short p=gm_globe_px[i];unsigned char c[3]={(unsigned char)((p>>11)<<3),(unsigned char)(((p>>5)&63)<<2),(unsigned char)((p&31)<<3)};fwrite(c,1,3,f);}fclose(f);}
static int find(const char*cc){int i;for(i=1;i<=GM_GLOBE_COUNTRIES;i++)if(!strcmp(gm_globe_countries[i].cc,cc))return i;return 0;}
/* which country is under the screen point of a lat/lon (tenths)? */
static int at(int lat10,int lon10){int px,py,c;if(!gm_globe_project(lat10,lon10,&px,&py))return -1;
 c=gm_globe_cell(px-(GM_GLOBE_CX-GM_GLOBE_R),py-(GM_GLOBE_CY-GM_GLOBE_R),gm_globe_cosh(gm_globe_lat2),gm_globe_sinh(gm_globe_lat2),0);return c<0?-2:gm_globe_grid[c];}
int main(int argc,char**argv){const char*out=argc>1?argv[1]:".";char path[400];int us=find("US"),fr=find("FR"),jp=find("JP"),br=find("BR"),au=find("AU");
 CHECK(gm_globe_alloc((H)1),"alloc");
 /* counts: France and Japan have stations */
 gm_country_count=2;memcpy(gm_country_list[0].cc,"FR",3);gm_country_list[0].count=500;memcpy(gm_country_list[1].cc,"JP",3);gm_country_list[1].count=90;gm_country_at=5;gm_globe_counts_take();
 CHECK(gm_globe_counts[fr]==500&&gm_globe_counts[jp]==90&&!gm_globe_counts[us],"counts");
 /* default view (30N 95W): the US is in front */
 gm_globe_render((H)1);snprintf(path,sizeof path,"%s/globe-americas.ppm",out);save(path);
 CHECK(at(395,-991)==us,"Kansas -> US (%d)",at(395,-991));CHECK(at(-108,-530)==br,"central Brazil -> BR (%d)",at(-108,-530));
 CHECK(at(-257,1345)==-1,"Australia hidden behind the globe");
 /* the centre pixel is the view centre */
 {int c=gm_globe_cell(GM_GLOBE_R,GM_GLOBE_R,gm_globe_cosh(gm_globe_lat2),gm_globe_sinh(gm_globe_lat2),0),row=c/GM_GLOBE_W,col=c%GM_GLOBE_W;
  CHECK(row>=118&&row<=122&&col>=168&&col<=172,"centre cell row %d col %d (want ~120, ~170)",row,col);}
 /* select France: the view turns to it, it is in the middle, tap there selects it */
 gm_globe_select(fr);CHECK(gm_ask_stations[0]=='F'&&gm_ask_stations[1]=='R',"asks FR stations");
 gm_globe_render((H)1);snprintf(path,sizeof path,"%s/globe-france.ppm",out);save(path);
 CHECK(at(466,23)==fr,"France centre -> FR");CHECK(at(-257,1345)==-1,"Australia hidden");
 gm_globe_sel=0;gm_globe_tap(GM_GLOBE_CX,GM_GLOBE_CY);CHECK(gm_globe_sel==fr,"tap on the centre selects France (%d)",gm_globe_sel);
 /* drag: half a radius to the left turns the globe east (about +28 degrees) */
 gm_globe_press(GM_GLOBE_CX,GM_GLOBE_CY);{int lon=gm_globe_lon2;CHECK(gm_globe_move(GM_GLOBE_CX-84,GM_GLOBE_CY),"drag moves");CHECK(gm_globe_lon2-lon>=50&&gm_globe_lon2-lon<=62,"lon +%d half-degrees",gm_globe_lon2-lon);}
 CHECK(gm_globe_release()==1,"drag consumed");gm_globe_press(10,10);CHECK(!gm_globe_move(400,400)&&!gm_globe_release(),"outside the globe: no drag");
 /* Japan and Australia from the Pacific */
 gm_globe_lat2=0;gm_globe_lon2=280;gm_globe_dirty=1;gm_globe_render((H)1);snprintf(path,sizeof path,"%s/globe-pacific.ppm",out);save(path);
 CHECK(at(378,1383)==jp,"Tokyo region -> JP");CHECK(at(-257,1345)==au,"Australia -> AU");CHECK(at(395,-991)==-1,"US hidden");
 /* across the date line and the poles: no crash, sane cells */
 {int la,lo,bad=0;for(la=-150;la<=150;la+=30)for(lo=-360;lo<=360;lo+=45){int x,y;gm_globe_lat2=la;gm_globe_lon2=lo;for(y=0;y<GM_GLOBE_D;y+=7)for(x=0;x<GM_GLOBE_D;x+=7){int c=gm_globe_cell(x,y,gm_globe_cosh(la),gm_globe_sinh(la),0);if(c>=GM_GLOBE_W*GM_GLOBE_H)bad++;}}
  CHECK(!bad,"all cells in range (%d bad)",bad);}
 /* stations: list rows play their URL */
 gm_globe_sel=fr;memcpy(gm_station_of,"FR",3);gm_station_count=2;
 {int i;for(i=0;i<2;i++){memset(&gm_station_list[i],0,sizeof gm_station_list[i]);gm_station_list[i].name[0]='A'+i;snprintf(gm_station_list[i].url,200,"http://s%d.example/live",i);gm_station_list[i].lat10=488;gm_station_list[i].lon10=23;}}
 gm_globe_tap(600,100+48+10);   /* panel x 444..776 */{char u[40];int i;for(i=0;i<39&&played[i];i++)u[i]=(char)played[i];u[i]=0;CHECK(!strcmp(u,"http://s1.example/live"),"second row plays (%s)",u);}
 CHECK(gm_usb_radio_n==2&&gm_usb_radio_at==1&&gm_page==0,"2.0.17: the station plays on the home page with the country's list (n=%u at=%u page=%d)",gm_usb_radio_n,gm_usb_radio_at,gm_page);gm_page=29;
 /* 2.0.17 list view (Settings > Radio view) */
 gm_radio_listview=-1;reg_has=0;CHECK(gm_radio_listview_get()==0,"no saved setting: the globe");
 CHECK(gm_radio_listview_set(1)&&reg_has&&reg_value==1,"list view saved");gm_radio_listview=-1;CHECK(gm_radio_listview_get()==1,"list view read back after restart");
 {U32 i;for(i=0;i<=GM_GLOBE_COUNTRIES;i++)gm_globe_counts[i]=0;}gm_globe_counts[fr]=7;gm_globe_counts[us]=9;gm_globe_counts[jp]=4;gm_globe_counts[br]=3;gm_globe_counts_at+=7;
 gm_rl_built_at=0xffffffffu;gm_rl_build();
 CHECK(gm_rl_n==4&&gm_rl_order[0]==br&&gm_rl_order[1]==fr&&gm_rl_order[2]==jp&&gm_rl_order[3]==us,"countries with stations, A-Z (n=%u)",gm_rl_n);
 gm_globe_sel=0;gm_station_count=0;memset(gm_station_of,0,3);gm_globe_press(GM_GLOBE_CX,GM_GLOBE_CY);CHECK(!gm_globe_move(GM_GLOBE_CX+80,GM_GLOBE_CY),"list view: no globe drag");
 gm_globe_tap(100,68+46+10);CHECK(gm_globe_sel==fr&&gm_ask_stations[0]=='F'&&gm_ask_stations[1]=='R'&&gm_ask_stations_offset==0,"second row picks France and asks for its first page");
 gm_globe_tap(GM_RL_X+6*53+10,404+10);CHECK(gm_rl_first==3,"S-T letter jumps to the first country at or after S: United States (%u)",gm_rl_first);
 /* paging: 10 loaded of 23; Next past the loaded rows asks for the next page at offset 10 */
 memcpy(gm_station_of,"FR",3);gm_station_count=10;gm_station_total=23;gm_station_seq=50;gm_globe_seen_stations=50;gm_globe_asked_at=0;gm_globe_first=0;gm_ask_stations[0]=0;
 gm_globe_tap(GM_GLOBE_PX+150,370);CHECK(gm_globe_first==5&&gm_ask_stations[0]=='F'&&gm_ask_stations_offset==10,"Next shows rows 6-10 and prefetches stations 11-20 (first=%u off=%u)",gm_globe_first,gm_ask_stations_offset);
 gm_station_seq++;gm_station_count=20;gm_globe_first=15;gm_ask_stations[0]=0;CHECK(gm_globe_first+GM_GLOBE_ROWS>=gm_station_count,"setup");
 gm_globe_first=15;gm_globe_tap(GM_GLOBE_PX+150,370);CHECK(gm_ask_stations[0]=='F'&&gm_ask_stations_offset==20,"Next at the end of the loaded stations loads the rest (off=%u)",gm_ask_stations_offset);
 gm_radio_listview_set(0);
 printf("%s\n",fails?"FAILED":"ALL PASS");return fails!=0;}

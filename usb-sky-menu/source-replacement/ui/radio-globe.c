/* Page 29: Internet radio as a globe (Sources > Net radio).
 *
 * Drag the globe to spin it, tap a country to list its stations (Radio Browser
 * directory through GET /radio/stations, cloud/API.md), tap a station to play it
 * through AzeraMusic.exe like any G Market music. Countries with stations are
 * drawn in colour, others pale; the chosen country glows and its located stations
 * show as dots.
 *
 * Rendering: an orthographic globe drawn pixel by pixel into a 16-bit DIB, with
 * integer maths only (the car build has no maths library): each screen pixel's
 * unit vector is tilted by the view latitude, then asin/atan tables give its
 * latitude/longitude and the 0.5-degree country grid (ui/globe-data.h, from
 * Natural Earth, public domain) gives its colour. About 90k pixels; it is only
 * redrawn when the view or the selection changes. */
#include "globe-data.h"
#define GM_GLOBE_R 192
#define GM_GLOBE_D (GM_GLOBE_R*2)
#define GM_GLOBE_CX 232
#define GM_GLOBE_CY 234
#define GM_GLOBE_ROWS 5
static unsigned char*gm_globe_grid;static short*gm_globe_z;static H gm_globe_dc,gm_globe_bm;static unsigned short*gm_globe_px;
static int gm_globe_lat2=60,gm_globe_lon2=-190;   /* view centre in half-degrees (30N, 95W) */
static int gm_globe_dirty=1,gm_globe_sel,gm_globe_drag,gm_globe_down,gm_globe_px0,gm_globe_py0,gm_globe_lat0,gm_globe_lon0;
static U32 gm_globe_counts[GM_GLOBE_COUNTRIES+1],gm_globe_counts_at,gm_globe_first,gm_globe_seen_stations,gm_globe_asked_at,gm_globe_more_at;
static int gm_globe_failed;static short gm_globe_q[GM_GLOBE_D];   /* pixel -> -1..1 in Q14 (columns; rows mirrored) */

/* sin/cos of a half-degree angle, Q14 */
static int gm_globe_sinh(int a){a%=720;if(a<0)a+=720;if(a<=180)return gm_globe_sin[a];if(a<=360)return gm_globe_sin[360-a];if(a<=540)return -gm_globe_sin[a-360];return -gm_globe_sin[720-a];}
static int gm_globe_cosh(int a){return gm_globe_sinh(a+180);}
static int gm_globe_alloc(H dc){
 if(gm_globe_failed)return 0;
 if(!gm_globe_grid){unsigned char*g=(unsigned char*)VirtualAlloc(0,GM_GLOBE_W*GM_GLOBE_H,0x1000u,4u);int r;if(!g){gm_globe_failed=1;return 0;}
  for(r=0;r<GM_GLOBE_H;r++){U32 at=gm_globe_row[r];int c=0;while(c<GM_GLOBE_W){int v=gm_globe_rle[at],n=gm_globe_rle[at+1];at+=2;while(n--&&c<GM_GLOBE_W)g[r*GM_GLOBE_W+c++]=(unsigned char)v;}}
  gm_globe_grid=g;}
 if(!gm_globe_z){short*z=(short*)VirtualAlloc(0,GM_GLOBE_D*GM_GLOBE_D*2,0x1000u,4u);int x,y;if(!z){gm_globe_failed=1;return 0;}
  /* z = sqrt(1-x^2-y^2) in Q14 per pixel, -1 outside the disc (integer square root) */
  for(y=0;y<GM_GLOBE_D;y++)for(x=0;x<GM_GLOBE_D;x++){int dx=2*x-GM_GLOBE_D+1,dy=2*y-GM_GLOBE_D+1;U32 rr=(U32)(GM_GLOBE_D*GM_GLOBE_D),d=(U32)(dx*dx+dy*dy);
    if(d>=rr){z[y*GM_GLOBE_D+x]=-1;continue;}
    {U32 v=(((rr-d)<<14)/rr)<<14,s=0,b=1u<<30;while(b>v)b>>=2;while(b){if(v>=s+b){v-=s+b;s=(s>>1)+b;}else s>>=1;b>>=2;}z[y*GM_GLOBE_D+x]=(short)(s>16384?16384:s);}}   /* Q28 -> sqrt -> Q14 */
  for(x=0;x<GM_GLOBE_D;x++)gm_globe_q[x]=(short)(((2*x-GM_GLOBE_D+1)*16384)/GM_GLOBE_D);
  gm_globe_z=z;}
 if(!gm_globe_dc){struct{U32 size;int w,h;unsigned short planes,bits;U32 comp,image,xppm,yppm,used,important,mask[3];} bi={40,GM_GLOBE_D,-GM_GLOBE_D,1,16,3,0,0,0,0,0,{0xf800,0x07e0,0x001f}};void*bits=0;
  gm_globe_bm=CreateDIBSection(dc,&bi,0,&bits,0,0);gm_globe_dc=gm_globe_bm?CreateCompatibleDC(dc):0;
  if(!gm_globe_bm||!gm_globe_dc||!bits){if(gm_globe_bm)DeleteObject(gm_globe_bm);if(gm_globe_dc)DeleteDC(gm_globe_dc);gm_globe_bm=gm_globe_dc=0;gm_globe_failed=1;return 0;}
  SelectObject(gm_globe_dc,gm_globe_bm);gm_globe_px=(unsigned short*)bits;}
 return 1;}
static unsigned short gm_globe_565(int r,int g,int b){return (unsigned short)(((r>>3)<<11)|((g>>2)<<5)|(b>>3));}
/* screen pixel -> grid cell (row*720+col), -1 outside the globe; also the lighting (0..256) */
static int gm_globe_cell(int x,int y,int c,int s,int*light){int dx=2*x-GM_GLOBE_D+1,dy=GM_GLOBE_D-1-2*y,zq=gm_globe_z[y*GM_GLOBE_D+x],X,Y,yw,zw,ax,az,a,lat,lon,row,col;
 if(zq<0)return -1;
 X=gm_globe_q[x];Y=-gm_globe_q[y];(void)dx;(void)dy;
 if(light){int l=(-X*6+Y*8+zq*12)/16;if(l<0)l=0;*light=160+(l>>7);}   /* soft light from the upper left */
 yw=(Y*c+zq*s)>>14;zw=(zq*c-Y*s)>>14;
 ax=yw<0?-yw:yw;if(ax>16384)ax=16384;lat=gm_globe_asin[ax>>4];if(yw<0)lat=-lat;
 ax=X<0?-X:X;az=zw<0?-zw:zw;
 if(!ax&&!az)a=0;else if(ax<=az)a=gm_globe_atan[(ax<<10)/az];else a=180-gm_globe_atan[(az<<10)/ax];
 if(zw<0)a=360-a;if(X<0)a=-a;
 lon=gm_globe_lon2+a;lon%=720;if(lon<0)lon+=720;      /* half-degrees east of 180W after +360 below */
 row=180-lat;if(row<0)row=0;if(row>=GM_GLOBE_H)row=GM_GLOBE_H-1;
 col=(lon+360)%720;return row*GM_GLOBE_W+col;}
/* Drawn like K.K. on the home screen: flat colour bands instead of a gradient,
 * warm cream/brown palette, near-black outline (scene.c colors[] 41,36,34) and a
 * cream highlight. Pixels outside the disc keep the page behind (no square). */
static void gm_globe_render(H dc){int x,y,c=gm_globe_cosh(gm_globe_lat2),s=gm_globe_sinh(gm_globe_lat2);static unsigned char prev[GM_GLOBE_D];
 if(dc)BitBlt(gm_globe_dc,0,0,GM_GLOBE_D,GM_GLOBE_D,dc,GM_GLOBE_CX-GM_GLOBE_R,GM_GLOBE_CY-GM_GLOBE_R,0x00cc0020);   /* the sky behind the corners */
 for(y=0;y<GM_GLOBE_D;y++){unsigned short*o=gm_globe_px+y*GM_GLOBE_D;int left=-1;
  for(x=0;x<GM_GLOBE_D;x++){int light=256,zq=gm_globe_z[y*GM_GLOBE_D+x],cell,idx,r,g,b,edge,band;
   if(zq<0){left=-1;prev[x]=255;continue;}   /* outside: the copied background stays */
   if(zq<2600){o[x]=gm_globe_565(41,36,34);left=-1;prev[x]=255;continue;}   /* thick cartoon outline */
   cell=gm_globe_cell(x,y,c,s,&light);idx=gm_globe_grid[cell];
   if(!idx){r=96;g=176;b=206;}                                   /* sea */
   else if(idx==gm_globe_sel){r=241;g=150;b=62;}                 /* the chosen country */
   else if(gm_globe_counts[idx]){static const unsigned char pal[6][3]={{196,214,122},{222,204,120},{178,206,126},{230,190,112},{204,200,112},{214,218,146}};const unsigned char*p=pal[idx%6];r=p[0];g=p[1];b=p[2];}
   else{r=226;g=223;b=210;}                                      /* no stations the car can play */
   edge=(left>=0&&left!=idx)||(prev[x]!=255&&prev[x]!=idx);
   if(edge&&(idx||left>0||prev[x]>0)){r=119;g=86;b=58;}          /* brown borders and coasts */
   /* three flat light bands, like K.K.'s cel shading */
   band=light>=236?268:light>=200?256:light>=176?230:208;
   r=r*band>>8;g=g*band>>8;b=b*band>>8;
   {int hx=x*1000/GM_GLOBE_D-300,hy=y*1000/GM_GLOBE_D-230,d=hx*hx*2+hy*hy*3;   /* cream shine, upper left: soft-edged oval */
    if(d<9000){r=(r+251*3)/4;g=(g+247*3)/4;b=(b+229*3)/4;}else if(d<16000){r=(r+251)/2;g=(g+247)/2;b=(b+229)/2;}}
   if(r>255)r=255;if(g>255)g=255;if(b>255)b=255;
   o[x]=gm_globe_565(r,g,b);left=idx;prev[x]=(unsigned char)idx;}}
 gm_globe_dirty=0;}
/* lat/lon (tenths of a degree) -> screen point; 0 when on the far side */
static int gm_globe_project(int lat10,int lon10,int*px,int*py){int la=lat10/5,lo=lon10/5-gm_globe_lon2,cl=gm_globe_cosh(la),x,yw,zw,c=gm_globe_cosh(gm_globe_lat2),s=gm_globe_sinh(gm_globe_lat2),Y,Z;
 x=(cl*gm_globe_sinh(lo))>>14;yw=gm_globe_sinh(la);zw=(cl*gm_globe_cosh(lo))>>14;
 Y=(yw*c-zw*s)>>14;Z=(yw*s+zw*c)>>14;if(Z<=0)return 0;
 *px=GM_GLOBE_CX+(x*GM_GLOBE_R>>14);*py=GM_GLOBE_CY-(Y*GM_GLOBE_R>>14);return 1;}

static void gm_globe_counts_take(void){U32 i,k;
 for(i=0;i<=GM_GLOBE_COUNTRIES;i++)gm_globe_counts[i]=0;
 for(k=0;k<gm_country_count;k++)for(i=1;i<=GM_GLOBE_COUNTRIES;i++)if(gm_globe_countries[i].cc[0]==gm_country_list[k].cc[0]&&gm_globe_countries[i].cc[1]==gm_country_list[k].cc[1]){gm_globe_counts[i]=gm_country_list[k].count;break;}
 gm_globe_counts_at=gm_country_at;gm_globe_dirty=1;}
static void gm_globe_open(void){U32 now=GetTickCount();
 if(!gm_country_at||now-gm_country_at>600000u)gm_ask_countries=1;
 gm_globe_drag=gm_globe_down=0;gm_globe_dirty=1;}
/* 2.0.17: stations come GM_STATIONS_PAGE at a time; off = how many are already loaded */
static void gm_globe_ask(int idx,U32 off){gm_ask_stations[0]=gm_globe_countries[idx].cc[0];gm_ask_stations[1]=gm_globe_countries[idx].cc[1];gm_ask_stations_offset=off;
 gm_globe_seen_stations=gm_station_seq;if(off)gm_globe_more_at=GetTickCount()|1u;else{gm_globe_asked_at=GetTickCount()|1u;gm_globe_more_at=0;}}
static void gm_globe_select(int idx){
 gm_globe_sel=idx;gm_globe_first=0;gm_globe_dirty=1;if(!idx)return;
 gm_globe_lat2=gm_globe_countries[idx].lat10/5;if(gm_globe_lat2>140)gm_globe_lat2=140;if(gm_globe_lat2<-140)gm_globe_lat2=-140;gm_globe_lon2=gm_globe_countries[idx].lon10/5;
 if(gm_station_of[0]!=gm_globe_countries[idx].cc[0]||gm_station_of[1]!=gm_globe_countries[idx].cc[1]||!gm_station_count)gm_globe_ask(idx,0);}
static int gm_globe_waiting(void){return gm_globe_asked_at&&gm_station_seq==gm_globe_seen_stations;}
static int gm_globe_shown_here(void){return gm_globe_sel&&gm_station_of[0]==gm_globe_countries[gm_globe_sel].cc[0]&&gm_station_of[1]==gm_globe_countries[gm_globe_sel].cc[1];}

/* ---- touch: drag spins, a tap picks a country (scene.c pen hooks) ---- */
static int gm_globe_inside(int x,int y){int dx=x-GM_GLOBE_CX,dy=y-GM_GLOBE_CY;return dx*dx+dy*dy<GM_GLOBE_R*GM_GLOBE_R;}
static int gm_radio_listview_get(void);
static void gm_globe_press(int x,int y){gm_globe_down=!gm_radio_listview_get()&&gm_globe_inside(x,y);gm_globe_drag=0;gm_globe_px0=x;gm_globe_py0=y;gm_globe_lat0=gm_globe_lat2;gm_globe_lon0=gm_globe_lon2;}
static int gm_globe_move(int x,int y){int dx=x-gm_globe_px0,dy=y-gm_globe_py0;
 if(!gm_globe_down)return 0;
 if(!gm_globe_drag&&dx*dx+dy*dy<100)return 0;gm_globe_drag=1;
 /* one globe radius of finger travel = about 57 degrees */
 gm_globe_lon2=gm_globe_lon0-dx*115/GM_GLOBE_R;gm_globe_lat2=gm_globe_lat0+dy*115/GM_GLOBE_R;
 if(gm_globe_lat2>150)gm_globe_lat2=150;if(gm_globe_lat2<-150)gm_globe_lat2=-150;gm_globe_dirty=1;return 1;}
/* 1 = the touch was a drag (consumed); 0 = treat it as a tap */
static int gm_globe_release(void){int d=gm_globe_drag;gm_globe_down=gm_globe_drag=0;return d;}
static int gm_globe_dragging(void){return gm_globe_drag;}

static void gm_globe_station_play(const GM_STATION*s){W url[260];U32 i;
 for(i=0;i<259&&s->url[i];i++)url[i]=(W)(unsigned char)s->url[i];url[i]=0;
 if(!gm_cloud_online()){controller_status=L("Internet radio needs Wi-Fi.");gm_ui_sound(GM_SFX_ERROR);return;}
 /* 2.0.17: the station plays on the home page with K.K. (usb-music.c radio source);
  * Previous / Next there move through this country's loaded stations. */
 (void)url;gm_usb_leave();
 {U32 k,at=0;for(k=0;k<gm_station_count&&k<GM_USB_RADIO_MAX;k++){gn_copy(gm_usb_radio_url[k],gm_station_list[k].url,sizeof gm_usb_radio_url[k]);gm_usb_radio_url[k][199]=0;
   gn_copy(gm_usb_radio_name[k],gm_station_list[k].name,sizeof gm_usb_radio_name[k]);gm_usb_radio_name[k][47]=0;if(&gm_station_list[k]==s)at=k;}
  gm_usb_radio_n=k;if(!k)return;gm_usb_radio_play(at);gm_page=0;bt_menu_open=0;}
 {W line[120],*o=controller_copy(line,L("Internet radio: "));controller_copy(o,s->name);logline(line);}}
/* K.K.-style palette (scene.c colors[]): cream, browns, near-black outline */
#define GM_KK_CREAM rgb(251,247,229)
#define GM_KK_INK rgb(41,36,34)
#define GM_KK_BROWN rgb(94,50,27)
#define GM_KK_TAN rgb(119,86,58)
#define GM_GLOBE_PX 444            /* station panel x */
#define GM_GLOBE_PW 332
static void gm_globe_name(int idx,W*out,U32 cap){U32 i;const char*n=gm_globe_countries[idx].name;for(i=0;i+1<cap&&n[i];i++)out[i]=(W)(unsigned char)n[i];out[i]=0;}
/* ---- 2.0.17: list view (Settings > "Radio: list") instead of the globe ----
 * The countries the globe knows that have playable stations, A-Z, six rows a page,
 * with letter-group jumps; the station panel on the right is the same. Saved as
 * HKCU\Software\GMarketStandalone\v1 "RadioListView" (DWORD 0/1), like the clock
 * format; the globe's bitmap is not even allocated while the list is used. */
static int gm_radio_listview=-1;
static int gm_radio_listview_get(void){
 if(gm_radio_listview<0){H key=0;U32 type=0,size=4,v=0;gm_radio_listview=0;
  if(!RegOpenKeyExW((H)0x80000001u,gm_clock_format_key,0,0,&key)&&key){
   if(!RegQueryValueExW(key,L("RadioListView"),0,&type,(unsigned char*)&v,&size)&&type==4&&size==4&&v<=1)gm_radio_listview=(int)v;RegCloseKey(key);}}
 return gm_radio_listview;}
static int gm_radio_listview_set(int on){H key=0;U32 v=on?1u:0u,disposition=0;int ok=0;
 gm_radio_listview=(int)v;
 if(!RegCreateKeyExW((H)0x80000001u,gm_clock_format_key,0,0,0,0,0,&key,&disposition)&&key){
  ok=!RegSetValueExW(key,L("RadioListView"),0,4,(const unsigned char*)&v,4);RegFlushKey(key);RegCloseKey(key);}
 return ok;}
#define GM_RL_ROWS 6
#define GM_RL_X 12
#define GM_RL_W 424
static unsigned char gm_rl_order[GM_GLOBE_COUNTRIES];static U32 gm_rl_n,gm_rl_first,gm_rl_built_at=0xffffffffu;
static int gm_rl_less(int a,int b){const char*p=gm_globe_countries[a].name,*q=gm_globe_countries[b].name;
 while(*p&&gn_lower(*p)==gn_lower(*q)){p++;q++;}return gn_lower(*p)<gn_lower(*q);}
static void gm_rl_build(void){U32 i,j;gm_rl_n=0;
 for(i=1;i<=GM_GLOBE_COUNTRIES;i++)if(gm_globe_counts[i]){unsigned char v=(unsigned char)i;for(j=gm_rl_n;j>0&&gm_rl_less(v,gm_rl_order[j-1]);j--)gm_rl_order[j]=gm_rl_order[j-1];gm_rl_order[j]=v;gm_rl_n++;}
 if(gm_rl_first>=gm_rl_n)gm_rl_first=0;gm_rl_built_at=gm_globe_counts_at;}
static const char*const gm_rl_groups[8]={"ABC","DEF","GHI","JKL","MNO","PQR","ST","UVWXYZ"};
static void gm_rl_draw(H dc){U32 i;W t[48],*o;
 if(gm_rl_built_at!=gm_globe_counts_at)gm_rl_build();
 shape(dc,1,GM_RL_X-4,62,GM_RL_W+8,290,20,GM_KK_CREAM,GM_KK_INK,3);
 if(!gm_rl_n){label(dc,!gm_cloud_online()?L("Needs Wi-Fi (Settings > Wi-Fi)"):gm_country_status&&gm_country_status!=200?L("Countries could not be loaded."):L("Loading countries..."),GM_RL_X,180,GM_RL_W,30,16,GM_KK_TAN,1);}
 for(i=0;i<GM_RL_ROWS&&gm_rl_first+i<gm_rl_n;i++){int idx=gm_rl_order[gm_rl_first+i],y=68+(int)i*46,sel=idx==gm_globe_sel;W name[40];
  shape(dc,1,GM_RL_X+4,y,GM_RL_W-8,42,14,sel?rgb(255,232,190):rgb(255,252,240),sel?GM_KK_BROWN:GM_KK_TAN,sel?3:2);
  gm_globe_name(idx,name,40);gm_chat_text(dc,name,GM_RL_X+16,y+8,GM_RL_W-130,26,16,700,GM_KK_BROWN,0x24|0x8000);
  o=controller_number(t,(int)gm_globe_counts[idx]);controller_copy(o,L(" stations"));label(dc,t,GM_RL_X+GM_RL_W-118,y,108,42,13,GM_KK_TAN,0);}
 {int less=gm_rl_first>0,more=gm_rl_first+GM_RL_ROWS<gm_rl_n;
  gm_puffy_button(dc,GM_RL_X,358,100,40,less,0);label(dc,L("Previous"),GM_RL_X,358,100,40,14,less?rgb(29,61,99):rgb(140,160,175),1);
  gm_puffy_button(dc,GM_RL_X+110,358,100,40,more,0);label(dc,L("Next"),GM_RL_X+110,358,100,40,14,more?rgb(29,61,99):rgb(140,160,175),1);
  if(gm_rl_n>GM_RL_ROWS){o=controller_number(t,(int)(gm_rl_first/GM_RL_ROWS+1));o=controller_copy(o,L(" / "));controller_number(o,(int)((gm_rl_n+GM_RL_ROWS-1)/GM_RL_ROWS));label(dc,t,GM_RL_X+214,358,110,40,15,GM_KK_TAN,0);}}
 for(i=0;i<8;i++){W g[8];U32 k;const char*s=gm_rl_groups[i];for(k=0;s[k]&&k<7;k++)g[k]=(W)s[k];g[k]=0;if(k>3){g[1]='-';g[2]=g[k-1];g[3]=0;}
  gm_puffy_button(dc,GM_RL_X+(int)i*53,404,50,40,gm_rl_n>0,0);label(dc,g,GM_RL_X+(int)i*53,404,50,40,13,rgb(29,61,99),1);}}
/* 1 = handled (the tap was on the list side) */
static int gm_rl_tap(int x,int y){
 if(x>=GM_RL_X+GM_RL_W)return 0;
 if(y>=68&&y<68+GM_RL_ROWS*46&&(y-68)%46<42){U32 k=gm_rl_first+(U32)((y-68)/46);if(k<gm_rl_n){int idx=gm_rl_order[k];
   if(idx!=gm_globe_sel)gm_globe_select(idx);else if(!gm_station_count&&!gm_globe_waiting())gm_globe_ask(idx,0);gm_ui_sound(GM_SFX_SELECT);}return 1;}
 if(y>=358&&y<398){if(x<GM_RL_X+100&&gm_rl_first){gm_rl_first=gm_rl_first>=GM_RL_ROWS?gm_rl_first-GM_RL_ROWS:0;gm_ui_sound(GM_SFX_TICK);}
  else if(x>=GM_RL_X+110&&x<GM_RL_X+210&&gm_rl_first+GM_RL_ROWS<gm_rl_n){gm_rl_first+=GM_RL_ROWS;gm_ui_sound(GM_SFX_TICK);}return 1;}
 if(y>=404&&y<444){int g=(x-GM_RL_X)/53;if(g>=0&&g<8&&(x-GM_RL_X)%53<50){U32 k;const char*s=gm_rl_groups[g];
   for(k=0;k<gm_rl_n;k++){char c=gn_lower(gm_globe_countries[gm_rl_order[k]].name[0]);if(c>=gn_lower(s[0]))break;}
   if(k>=gm_rl_n&&gm_rl_n)k=gm_rl_n-1;gm_rl_first=k;gm_ui_sound(GM_SFX_TICK);}return 1;}
 return 1;}
/* The callout pinned to the chosen country: name and station count in a cream bubble. */
static void gm_globe_callout(H dc){int px,py,bw=200,bh=50,bx,by;W name[40],t[48],*o;POINT tri[3];const GM_GLOBE_COUNTRY*c;
 if(!gm_globe_sel)return;c=&gm_globe_countries[gm_globe_sel];
 if(!gm_globe_project(c->lat10,c->lon10,&px,&py))return;
 gm_globe_name(gm_globe_sel,name,40);
 bx=px-bw/2;by=py-bh-26;if(bx<8)bx=8;if(bx+bw>GM_GLOBE_PX-8)bx=GM_GLOBE_PX-8-bw;if(by<44){by=py+26;}
 /* pointer: ink then cream, so it has the same outline as the bubble */
 {int tipy=by>py?by+2:by+bh-2,ty=by>py?py+8:py-8,cx=px<bx+20?bx+20:px>bx+bw-20?bx+bw-20:px;
  tri[0].x=cx-11;tri[0].y=tipy;tri[1].x=cx+11;tri[1].y=tipy;tri[2].x=px;tri[2].y=ty;icon_poly(dc,tri,3,GM_KK_INK);
  tri[0].x=cx-8;tri[1].x=cx+8;tri[2].y=by>py?ty+4:ty-4;icon_poly(dc,tri,3,GM_KK_CREAM);}
 shape(dc,1,bx,by,bw,bh,18,GM_KK_CREAM,GM_KK_INK,3);
 label(dc,name,bx+8,by+3,bw-16,26,17,GM_KK_BROWN,1);
 o=t;if(gm_globe_counts[gm_globe_sel]){o=controller_number(o,(int)gm_globe_counts[gm_globe_sel]);controller_copy(o,L(" stations"));}else controller_copy(o,L("no stations listed"));
 label(dc,t,bx+8,by+27,bw-16,20,13,GM_KK_TAN,0);
 shape(dc,2,px-6,py-6,13,13,0,rgb(241,150,62),GM_KK_INK,2);}
static void gm_globe_draw(H dc){U32 i;W t[120],*o;
 if(gm_globe_counts_at!=gm_country_at)gm_globe_counts_take();
 if(gm_radio_listview_get())gm_rl_draw(dc);
 else{
 if(gm_globe_alloc(dc)){if(gm_globe_dirty)gm_globe_render(dc);BitBlt(dc,GM_GLOBE_CX-GM_GLOBE_R,GM_GLOBE_CY-GM_GLOBE_R,GM_GLOBE_D,GM_GLOBE_D,gm_globe_dc,0,0,0x00cc0020);}
 else label(dc,L("Not enough memory for the globe."),40,200,380,40,16,rgb(170,60,40),1);
 /* located stations of the chosen country */
 if(gm_globe_shown_here())for(i=0;i<gm_station_count;i++){int px,py;if(gm_station_list[i].lat10==9990)continue;
  if(gm_globe_project(gm_station_list[i].lat10,gm_station_list[i].lon10,&px,&py))shape(dc,2,px-4,py-4,9,9,0,GM_KK_CREAM,GM_KK_INK,2);}
 if(!gm_globe_drag)gm_globe_callout(dc);}
 /* station panel, in the same cream-and-ink style */
 shape(dc,1,GM_GLOBE_PX,62,GM_GLOBE_PW,290,20,GM_KK_CREAM,GM_KK_INK,3);
 if(!gm_globe_sel){int lv=gm_radio_listview_get();label(dc,lv?L("Pick a country"):L("Spin the globe"),GM_GLOBE_PX,74,GM_GLOBE_PW,34,22,GM_KK_BROWN,1);
  gm_chat_text(dc,lv?L("Tap a country on the left to hear its stations. The letters jump through the list. (Settings can switch back to the globe.)"):L("Drag to turn it, then tap a country to hear its stations. Coloured countries have stations the car can play."),GM_GLOBE_PX+18,114,GM_GLOBE_PW-36,96,15,400,GM_KK_TAN,0x11);
  if(gm_country_count){o=controller_number(t,(int)gm_country_count);controller_copy(o,L(" countries with radio"));label(dc,t,GM_GLOBE_PX,220,GM_GLOBE_PW,24,15,GM_KK_BROWN,1);}}
 else{W name[40];gm_globe_name(gm_globe_sel,name,40);
  label(dc,name,GM_GLOBE_PX+10,66,GM_GLOBE_PW-20,30,20,GM_KK_BROWN,1);
  /* 2.0.16 car run: a failed or slow request was shown as "No stations the car can
   * play here" (gm_globe_seen_stations was never set). Now: loading / failed + retry / none. */
  if(!gm_cloud_online())label(dc,L("Needs Wi-Fi (Settings > Wi-Fi)"),GM_GLOBE_PX,150,GM_GLOBE_PW,30,16,GM_KK_TAN,0);
  else if(!gm_station_count&&(!gm_globe_shown_here()||gm_globe_waiting()))label(dc,L("Loading stations..."),GM_GLOBE_PX,150,GM_GLOBE_PW,30,16,GM_KK_TAN,0);
  else if(!gm_station_count&&gm_station_status!=200){label(dc,L("Stations could not be loaded."),GM_GLOBE_PX,140,GM_GLOBE_PW,26,16,GM_KK_TAN,0);
   label(dc,L("Tap the country again to retry."),GM_GLOBE_PX,168,GM_GLOBE_PW,24,14,GM_KK_TAN,0);}
  else if(!gm_station_count)label(dc,L("No stations the car can play here."),GM_GLOBE_PX,150,GM_GLOBE_PW,30,16,GM_KK_TAN,0);
  else for(i=0;i<GM_GLOBE_ROWS&&gm_globe_first+i<gm_station_count;i++){const GM_STATION*s=&gm_station_list[gm_globe_first+i];int y=100+(int)i*48;
   shape(dc,1,GM_GLOBE_PX+10,y,GM_GLOBE_PW-20,44,16,rgb(255,252,240),GM_KK_TAN,2);gm_symbol(dc,GM_ICON_PLAY,GM_GLOBE_PX+16,y+8,28,1);
   gm_chat_text(dc,s->name,GM_GLOBE_PX+50,y+2,GM_GLOBE_PW-66,24,15,700,GM_KK_BROWN,0x24|0x8000);gm_chat_text(dc,s->genre,GM_GLOBE_PX+50,y+22,GM_GLOBE_PW-66,20,12,400,GM_KK_TAN,0x24|0x8000);}}
 {int more=gm_globe_sel&&(gm_globe_first+GM_GLOBE_ROWS<gm_station_count||(gm_globe_shown_here()&&gm_station_count<gm_station_total)),less=gm_globe_first>0;
  gm_puffy_button(dc,GM_GLOBE_PX,358,100,40,less,0);label(dc,L("Previous"),GM_GLOBE_PX,358,100,40,14,less?rgb(29,61,99):rgb(140,160,175),1);
  gm_puffy_button(dc,GM_GLOBE_PX+110,358,100,40,more,0);label(dc,L("Next"),GM_GLOBE_PX+110,358,100,40,14,more?rgb(29,61,99):rgb(140,160,175),1);
  if(gm_globe_more_at&&gm_globe_waiting()&&gm_globe_shown_here())label(dc,L("Loading..."),GM_GLOBE_PX+214,358,110,40,15,GM_KK_TAN,0);
  else if(gm_globe_shown_here()&&gm_station_count>GM_GLOBE_ROWS){U32 all=gm_station_total>gm_station_count?gm_station_total:gm_station_count;
   o=controller_number(t,(int)(gm_globe_first/GM_GLOBE_ROWS+1));o=controller_copy(o,L(" / "));controller_number(o,(int)((all+GM_GLOBE_ROWS-1)/GM_GLOBE_ROWS));label(dc,t,GM_GLOBE_PX+214,358,110,40,15,GM_KK_TAN,0);}}
 if(!gm_cloud_online())label(dc,L("Internet radio needs Wi-Fi (Settings > Wi-Fi)."),GM_GLOBE_PX,402,GM_GLOBE_PW,18,13,rgb(170,60,40),0);}
static void gm_globe_tap(int x,int y){
 if(gm_radio_listview_get()&&gm_rl_tap(x,y))return;
 if(!gm_radio_listview_get()&&gm_globe_inside(x,y)&&gm_globe_grid&&gm_globe_z){int px=x-(GM_GLOBE_CX-GM_GLOBE_R),py=y-(GM_GLOBE_CY-GM_GLOBE_R),cell;
  if(px<0||py<0||px>=GM_GLOBE_D||py>=GM_GLOBE_D)return;
  cell=gm_globe_cell(px,py,gm_globe_cosh(gm_globe_lat2),gm_globe_sinh(gm_globe_lat2),0);
  if(cell>=0){int idx=gm_globe_grid[cell];if(idx&&idx!=gm_globe_sel){gm_globe_select(idx);gm_ui_sound(GM_SFX_SELECT);}
   else if(idx&&!gm_station_count&&!gm_globe_waiting()){gm_globe_ask(idx,0);gm_ui_sound(GM_SFX_SELECT);}   /* retry */
   else if(!idx)gm_ui_sound(GM_SFX_TICK);}
  return;}
 if(y>=358&&y<398){if(x>=GM_GLOBE_PX&&x<GM_GLOBE_PX+100&&gm_globe_first){gm_globe_first-=GM_GLOBE_ROWS;gm_ui_sound(GM_SFX_TICK);}
  else if(x>=GM_GLOBE_PX+110&&x<GM_GLOBE_PX+210&&gm_globe_first+GM_GLOBE_ROWS<gm_station_count){gm_globe_first+=GM_GLOBE_ROWS;gm_ui_sound(GM_SFX_TICK);
   if(gm_globe_first+2*GM_GLOBE_ROWS>gm_station_count&&gm_station_count<gm_station_total&&!gm_globe_waiting())gm_globe_ask(gm_globe_sel,gm_station_count);}   /* prefetch the next 10 */
  else if(x>=GM_GLOBE_PX+110&&x<GM_GLOBE_PX+210&&gm_globe_sel&&gm_globe_shown_here()&&gm_station_count<gm_station_total&&!gm_globe_waiting()){gm_globe_ask(gm_globe_sel,gm_station_count);gm_ui_sound(GM_SFX_TICK);}
  return;}
 if(gm_globe_sel&&gm_globe_shown_here()&&x>=GM_GLOBE_PX+10&&x<GM_GLOBE_PX+GM_GLOBE_PW-10&&y>=100&&y<100+GM_GLOBE_ROWS*48&&(y-100)%48<44){U32 i=gm_globe_first+(U32)((y-100)/48);if(i<gm_station_count)gm_globe_station_play(&gm_station_list[i]);}}

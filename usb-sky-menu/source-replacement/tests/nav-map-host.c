/* Host harness for ui/nav-map.c + ui/inflate.c (validate-nav-map.py).
 *  nav-map-host <file.azmap> inflate            -> one line per tile: level key rawlen fnv32
 *  nav-map-host <file.azmap> render out.ppm lat lon zoom   -> draws the page with a fake
 *      GPS fix at lat/lon (degrees), software GDI into 800x480, prints checks */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#define GM_MAP_HOST 1
typedef uint32_t U32;typedef uint16_t W;typedef void*H;
#define L(s) ((const W*)u##s)
typedef struct{long x,y;}POINT;typedef struct{long left,top,right,bottom;}RECT;
typedef struct{H dc,bm,old;}CACHE;
enum{GM_NAV_TOP=424};
enum{GM_SFX_NONE,GM_SFX_TICK,GM_SFX_SELECT};
static const W*controller_status;
static void gm_key_target(int x,int y,int w,int h,int enabled){(void)x;(void)y;(void)w;(void)h;(void)enabled;}
static void gm_ui_sound(int k){(void)k;}
static U32 rgb(int r,int g,int b){return (U32)(r|(g<<8)|(b<<16));}
static W*controller_copy(W*o,const W*s){while(*s)*o++=*s++;*o=0;return o;}
static W*controller_number(W*o,int v){char b[16];int i,n=sprintf(b,"%d",v);for(i=0;i<n;i++)*o++=(W)b[i];*o=0;return o;}
/* GPS stand-ins (ui/gps-feed.c) */
enum {GM_GPS_NO_TOOLHELP=1,GM_GPS_NO_DRFISH,GM_GPS_OPEN_FAILED,GM_GPS_WRONG_BUILD,GM_GPS_READ_FAILED,GM_GPS_WAITING,GM_GPS_LIVE};
static U32 gm_gps_state,gm_gps_seq_seen=1;static int gm_gps_fix,gm_gps_sats,gm_gps_lat36,gm_gps_lon36,gm_gps_speed10,gm_gps_heading10;
static void gm_gps_text(W*t){controller_copy(t,L("GPS: waiting"));}
/* files */
static const char*map_path,*route_path;
typedef struct {U32 attr,time[6],high,low,oid;W name[260];} GM_STORAGE_FIND;
static int find_calls;
static H FindFirstFileW(const W*p,GM_STORAGE_FIND*f){find_calls++;if(p[1]!='D'||p[5]!='B')return (H)(intptr_t)-1;   /* only \DiskB\Maps\ */
 {int k=0,i;const char*n;while(p[k])k++;n=(k>5&&p[k-1]=='e')?"GA.azroute":"GA.azmap";if(n[3]=='r'&&!route_path)return (H)(intptr_t)-1;for(i=0;n[i];i++)f->name[i]=(W)n[i];f->name[i]=0;}return (H)7;}
static int FindClose(H h){(void)h;return 1;}
static FILE*fh;
static H CreateFileW(const W*p,U32 a,U32 s,void*x,U32 d,U32 f,H t){int k=0;(void)a;(void)s;(void)x;(void)d;(void)f;(void)t;while(p[k])k++;fh=fopen(p[k-1]=='e'?route_path:map_path,"rb");return fh?(H)fh:(H)(intptr_t)-1;}
static U32 SetFilePointer(H h,int off,int*hi,U32 m){(void)hi;(void)m;return fseek((FILE*)h,off,SEEK_SET)?0xffffffffu:(U32)off;}
static int ReadFile(H h,void*d,U32 n,U32*got,void*o){(void)o;*got=(U32)fread(d,1,n,(FILE*)h);return 1;}
static U32 host_clock_ms;
static U32 GetTickCount(void){static U32 t=1000;return host_clock_ms?host_clock_ms:(t+=3);}
static void*VirtualAlloc(void*a,U32 n,U32 t,U32 p){(void)a;(void)t;(void)p;return calloc(1,n);}
/* software GDI: one 800x480 screen, one 800x368 cache */
typedef struct{int w,h;uint32_t*px;U32 pen,brush;int penw;}SURF;
static SURF screen,cachesurf;static long polylines,polygons,points_drawn;
typedef struct{int kind,w;U32 c;}GDIOBJ;
static H CreatePen(int st,int w,U32 c){GDIOBJ*o=(GDIOBJ*)malloc(sizeof(GDIOBJ));(void)st;if(!o)return 0;o->kind=1;o->w=w;o->c=c;return (H)o;}
static H CreateSolidBrush(U32 c){GDIOBJ*o=(GDIOBJ*)malloc(sizeof(GDIOBJ));if(!o)return 0;o->kind=2;o->w=0;o->c=c;return (H)o;}
static int DeleteObject(H o){if(o)free(o);return 1;}
static H SelectObject(H dc,H o){SURF*s=(SURF*)dc;GDIOBJ*g=(GDIOBJ*)o;if(!g)return 0;if(g->kind==1){s->pen=g->c;s->penw=g->w;}else if(g->kind==2)s->brush=g->c;return 0;}
static void put(SURF*s,int x,int y,U32 c){if(x>=0&&y>=0&&x<s->w&&y<s->h)s->px[y*s->w+x]=c;}
static void dot(SURF*s,int x,int y,int w,U32 c){int r=w/2,dx,dy;for(dy=-r;dy<=r;dy++)for(dx=-r;dx<=r;dx++)if(dx*dx+dy*dy<=r*r+r)put(s,x+dx,y+dy,c);}
static int Polyline(H dc,const void*vp,int n){SURF*s=(SURF*)dc;const POINT*p=vp;int i;polylines++;points_drawn+=n;
 for(i=0;i+1<n;i++){long x0=p[i].x,y0=p[i].y,x1=p[i+1].x,y1=p[i+1].y,dx=labs(x1-x0),dy=-labs(y1-y0),sx=x0<x1?1:-1,sy=y0<y1?1:-1,e=dx+dy,k=0;
  if((x0<-50&&x1<-50)||(y0<-50&&y1<-50)||(x0>s->w+50&&x1>s->w+50)||(y0>s->h+50&&y1>s->h+50))continue;
  for(;k<4000;k++){dot(s,(int)x0,(int)y0,s->penw,s->pen);if(x0==x1&&y0==y1)break;long e2=2*e;if(e2>=dy){e+=dy;x0+=sx;}if(e2<=dx){e+=dx;y0+=sy;}}}return 1;}
static int Polygon(H dc,const void*vp,int n){SURF*s=(SURF*)dc;const POINT*p=vp;int y,i;polygons++;
 for(y=0;y<s->h;y++){double xs[512];int m=0,a,b;for(i=0;i<n&&m<510;i++){const POINT*u=&p[i],*v=&p[(i+1)%n];if((u->y<=y&&v->y>y)||(v->y<=y&&u->y>y))xs[m++]=u->x+(double)(y-u->y)*(v->x-u->x)/(double)(v->y-u->y);}
  for(a=0;a<m;a++)for(b=a+1;b<m;b++)if(xs[b]<xs[a]){double t=xs[a];xs[a]=xs[b];xs[b]=t;}
  for(a=0;a+1<m;a+=2){int x;for(x=(int)xs[a];x<=(int)xs[a+1];x++)put(s,x,y,s->brush);}}
 if(s->penw>=1){POINT q[64];int k;for(k=0;k<n&&k<63;k++)q[k]=p[k];q[k]=p[0];Polyline(dc,q,k+1);polylines--;}   /* outline with the selected pen */
 return 1;}
static int FillRect(H dc,const void*r,H br){SURF*s=(SURF*)dc;const RECT*q=r;int x,y;U32 c=((GDIOBJ*)br)->c;for(y=(int)q->top;y<q->bottom;y++)for(x=(int)q->left;x<q->right;x++)put(s,x,y,c);return 1;}
static int cache_create(CACHE*c,H dc,int w,int h){(void)dc;cachesurf.w=w;cachesurf.h=h;cachesurf.px=calloc((size_t)w*h,4);c->dc=(H)&cachesurf;return 1;}
static int BitBlt(H d,int x,int y,int w,int h,H s,int sx,int sy,U32 rop){SURF*D=(SURF*)d,*S=(SURF*)s;int i,j;(void)rop;for(j=0;j<h;j++)for(i=0;i<w;i++){int u=sx+i,v=sy+j;if(u>=0&&v>=0&&u<S->w&&v<S->h)put(D,x+i,y+j,S->px[v*S->w+u]);}return 1;}
static void shape(H dc,int kind,int x,int y,int w,int h,int r,U32 c,U32 o,int ow){SURF*s=(SURF*)dc;int i,j,rad=r/2;(void)kind;
 for(j=0;j<h;j++)for(i=0;i<w;i++){int dx=i<rad?rad-i:i>=w-rad?i-(w-rad-1):0,dy=j<rad?rad-j:j>=h-rad?j-(h-rad-1):0;
 if(dx*dx+dy*dy>rad*rad)continue;
 put(s,x+i,y+j,(i<ow||j<ow||i>=w-ow||j>=h-ow||(dx*dx+dy*dy>(rad-ow)*(rad-ow)))?o:c);}}
static W last_label[8][200];static int nlabels;
static int host_font_variant;
#include "../build/nav-map/host-font.h"
static const HOST_GLYPH*glyph(int code,int size,int bold){int i;const HOST_GLYPH*best=0;int error=999;
 for(i=0;i<(int)(sizeof host_glyphs/sizeof host_glyphs[0]);i++){const HOST_GLYPH*g=&host_glyphs[i];int e=abs(size-g->size);if(g->variant==host_font_variant&&g->code==code&&g->bold==bold&&e<error){error=e;best=g;}}return best;}
static void label(H dc,const W*t,int x,int y,int w,int h,int size,U32 c,int bold){int i,tw=0,px,py;
 if(nlabels<8){for(i=0;t[i]&&i<199;i++)last_label[nlabels][i]=t[i];last_label[nlabels][i]=0;nlabels++;}
 for(i=0;t[i];i++){const HOST_GLYPH*g=glyph(t[i],size,bold);if(g)tw+=g->w;}
 px=x+(w-tw)/2;py=y+(h-size-6)/2;
 for(i=0;t[i];i++){const HOST_GLYPH*g=glyph(t[i],size,bold);int a,b;if(!g)continue;
  for(b=0;b<g->h;b++)for(a=0;a<g->w;a++){int xx=px+a,yy=py+b,alpha=host_font[g->off+b*g->w+a];SURF*d=(SURF*)dc;U32 old,col=0;int ch;
   if(!alpha||xx<x||xx>=x+w||yy<y||yy>=y+h||xx<0||yy<0||xx>=d->w||yy>=d->h)continue;old=d->px[yy*d->w+xx];
   for(ch=0;ch<24;ch+=8)col|=((((old>>ch)&255)*(255-alpha)+((c>>ch)&255)*alpha)/255)<<ch;put(d,xx,yy,col);
  }px+=g->w;}
}
static U32 host_road_ink,host_road_halo;
static void host_road_text(H dc,const W*t,int cx,int cy,int angle,int size){int i,width=0,offset,pass;double theta=-angle*3.141592653589793/180.0,co=cos(theta),si=sin(theta);
 for(i=0;t[i];i++){const HOST_GLYPH*g=glyph(t[i],size,0);if(g)width+=g->w;}
 for(pass=0;pass<5;pass++){U32 color=pass==4?host_road_ink:host_road_halo;int ox=pass==0?-1:pass==1?1:0,oy=pass==2?-1:pass==3?1:0;offset=-width/2;
  for(i=0;t[i];i++){const HOST_GLYPH*g=glyph(t[i],size,0);int a,b;if(!g)continue;
   for(b=0;b<g->h;b++)for(a=0;a<g->w;a++)if(host_font[g->off+b*g->w+a]>110){double u=offset+a,v=b-g->h/2;put((SURF*)dc,cx+(int)round(u*co-v*si)+ox,cy+(int)round(u*si+v*co)+oy,color);}
   offset+=g->w;
  }
 }
}
#include "../ui/inflate.c"
#include "../ui/nav-map.c"
static void pr(const W*w){while(*w)putchar((char)*w++);}
static void save(const char*path){FILE*f=fopen(path,"wb");int i;fprintf(f,"P6\n800 480\n255\n");for(i=0;i<800*480;i++){U32 c=screen.px[i];fputc(c&255,f);fputc((c>>8)&255,f);fputc((c>>16)&255,f);}fclose(f);}
int main(int argc,char**argv){int fails=0;
 if(argc<3)return 2;map_path=argv[1];
 if(!strcmp(argv[2],"inflate")){U32 Lv,i;FILE*o=stdout;if(!gm_map_open()){printf("open failed %u\n",gm_map_err);return 1;}
  for(Lv=0;Lv<gm_map_nlevels;Lv++)for(i=0;i<gm_map_lv[Lv].count;i++){GM_MAP_ROW*r=&gm_map_lv[Lv].rows[i];static unsigned char out[200000];int n;U32 h=2166136261u,k;
   gm_map_read_at(r->off,gm_map_zbuf,r->zsize);n=gm_inflate_zlib(gm_map_zbuf,r->zsize,out,sizeof out);
   if(n>0)for(k=0;k<(U32)n;k++){h^=out[k];h*=16777619u;}fprintf(o,"%u %u %d %u\n",Lv,r->key,n,n>0?h:0);}
  return 0;}
 if(!strcmp(argv[2],"route")&&argc>=5){   /* map route out.ppm: trips, then the first trip drawn in 2D and 3D */
  static const double trips[3][4]={{33.7550,-84.3900,33.7845,-84.3830},{33.7550,-84.3900,32.8407,-83.6324},{33.7550,-84.3900,32.0809,-81.0912}};
  static const char*names[3]={"downtown Atlanta -> Midtown","Atlanta -> Macon","Atlanta -> Savannah"};int i,fails=0;route_path=argv[3];
  screen.w=800;screen.h=480;screen.px=calloc(800*480,4);gm_map_open();if(!gm_map_ok){printf("FAIL map\n");return 1;}
  for(i=2;i>=0;i--){int ok=gm_route_start((int)(trips[i][0]*1e6),(int)(trips[i][1]*1e6),(int)(trips[i][2]*1e6),(int)(trips[i][3]*1e6)),k;
   printf("%s: %s err=%u explored=%u pts=%u turns=%u %.1f mi %u min (%u ms host)\n",names[i],ok?"OK":"FAIL",gm_rt_err,gm_route_explored,gm_route_npts,gm_route_nturns,gm_route_total_m/1609.0,gm_route_total_s/60,gm_route_ms);
   if(!ok){fails++;continue;}
   for(k=0;k<(int)gm_route_nturns&&k<(i?6:12);k++){const GM_ROUTE_TURN*r=&gm_route_turns[k];printf("   %2d at %5.1f mi: ",k,r->dist_m/1609.0);pr(gm_route_kind_text(r->kind));
    if(r->name<gm_map_names_count&&gm_map_names_load())printf(" onto %s",gm_map_names+gm_map_name_at[r->name]);printf("\n");}}
  /* draw trip 0 (computed last) on the 2D map and the 3D view, car at the start */
  gm_gps_state=GM_GPS_LIVE;gm_gps_fix=2;gm_gps_sats=9;gm_gps_lat36=(int)(33.7550*3600000.0);gm_gps_lon36=(int)(-84.3900*3600000.0);gm_gps_speed10=100;gm_gps_heading10=0;
  gm_map_follow=1;gm_map_zoom=7;gm_map_poll();gm_route_progress(gm_map_car_lat3,gm_map_car_lon3);nlabels=0;gm_map_dirty=1;gm_map_draw((H)&screen);save(argv[4]);
  {int i2;printf("2D labels:");for(i2=0;i2<nlabels;i2++){printf(" [");pr(last_label[i2]);printf("]");}printf("\n");}
  {char p3[300];snprintf(p3,sizeof p3,"%s.3d.ppm",argv[4]);memset(screen.px,0,800*480*4);gm_map_3d=1;gm_map_cam=2;gm_map_dirty=1;gm_map_poll();gm_map_draw((H)&screen);save(p3);}
  printf(fails?"FAILED\n":"ALL PASS\n");return fails!=0;}
 if(!strcmp(argv[2],"default")&&argc>=4){char file[400];
  screen.w=800;screen.h=480;screen.px=calloc(800*480,4);gm_map_open_page();
  if(!gm_map_ok||gm_map_clat!=GM_MAP_START_LAT||gm_map_clon!=GM_MAP_START_LON||gm_map_have_fix()){printf("FAIL initial location\n");return 1;}
  gm_map_draw((H)&screen);save(argv[3]);gm_map_3d=1;gm_map_dirty=1;gm_map_draw((H)&screen);snprintf(file,sizeof file,"%s.3d.ppm",argv[3]);save(file);
  gm_gps_state=GM_GPS_LIVE;gm_gps_fix=2;gm_gps_lat36=(int)(33.767397*3600000.0);gm_gps_lon36=(int)(-84.385387*3600000.0);gm_gps_heading10=40;gm_gps_speed10=100;gm_gps_seq_seen++;gm_map_poll();
  if(abs(gm_map_clat-33767397)>400||abs(gm_map_clon+84385387)>400){printf("FAIL GPS overrides default\n");return 1;}
  puts("ALL PASS: Building 38300 initial viewport; no simulated fix; live GPS replaces the start point");return 0;
 }
 if(!strcmp(argv[2],"car")){   /* close-ups of the 3D car alone: rel angles 0, 25, -40, 90 */
  int rels[4]={0,25,-40,90},i;GM_MAP_CAM k;screen.w=800;screen.h=480;screen.px=calloc(800*480,4);
  {RECT r={0,0,800,480};FillRect((H)&screen,&r,CreateSolidBrush(rgb(236,232,218)));}
  k.lat=k.lon=0;k.cosq=16384;k.s=0;k.c=16384;k.dist=320;k.height=90;
  for(i=0;i<4;i++){SURF sub={800,368,0,0,0,0};int x,y;sub.px=calloc(800*368,4);{RECT r={0,0,800,368};FillRect((H)&sub,&r,CreateSolidBrush(rgb(236,232,218)));}
   gm_map_car3d((H)&sub,&k,0,0,rels[i]);
   for(y=0;y<240;y++)for(x=0;x<400;x++)put(&screen,(i%2)*400+x,(i/2)*240+y,sub.px[(y+120)*800+x+200]);}
  save(argv[3]);printf("car close-ups saved\n");return 0;}
 if(!strcmp(argv[2],"render")&&argc>=7){double lat=atof(argv[4]),lon=atof(argv[5]);int zoom=atoi(argv[6]);
  screen.w=800;screen.h=480;screen.px=calloc(800*480,4);
  gm_gps_state=GM_GPS_LIVE;gm_gps_fix=2;gm_gps_sats=9;gm_gps_lat36=(int)(lat*3600000.0);gm_gps_lon36=(int)(lon*3600000.0);gm_gps_heading10=450;gm_gps_speed10=134;
  if(argc>=9&&!strcmp(argv[7],"3d"))gm_gps_heading10=atoi(argv[8])*10;
  gm_map_open_page();
  if(!gm_map_ok){printf("FAIL open err=%u\n",gm_map_err);return 1;}
  if(argc>=9&&!strcmp(argv[7],"3d")){gm_map_3d=1;gm_map_cam=zoom;gm_map_poll();gm_map_draw((H)&screen);save(argv[3]);
   printf("3d tiles=%u polylines=%ld polygons=%ld labels=%d buildings=%d trees=%d street=",gm_map_render_tiles,polylines,polygons,gm_map_labels3_count,gm_map_buildings3,gm_map_trees3);pr(gm_map_street);printf("\n");
   if(!gm_map_render_tiles||polylines<50||polygons<GM_CAR_FACES){printf("FAIL 3d nothing drawn\n");return 1;}
   {int c=gm_map_cam;gm_map_tap(750,90);if(gm_map_cam!=(c?c-1:0)){printf("FAIL 3d camera zoom\n");return 1;}gm_map_tap(750,150);if(gm_map_cam!=(c?c:1)){printf("FAIL 3d camera zoom out\n");return 1;}}
   gm_map_tap(750,280);if(gm_map_3d){printf("FAIL 3D/2D toggle\n");return 1;}
   printf("ok 3d: camera zoom, 3D/2D toggle\nALL PASS\n");return 0;}
  gm_map_zoom=zoom;gm_map_poll();gm_map_draw((H)&screen);save(argv[3]);
  printf("tiles=%u polylines=%ld polygons=%ld points=%ld level=%d street=",gm_map_render_tiles,polylines,polygons,points_drawn,(gm_map_span[zoom]>=800000?0:gm_map_span[zoom]>50000?1:2));pr(gm_map_street);printf("\nlabels:");
  {int i;for(i=0;i<nlabels;i++){printf(" [");pr(last_label[i]);printf("]");}}printf("\n");
  if(!gm_map_render_tiles||polylines<10){printf("FAIL nothing drawn\n");fails++;}
  /* pan: drag 200 px left moves the centre east; follow turns off */
  {int lon0=gm_map_clon;gm_map_press(400,240);gm_map_move(200,240);gm_map_release();
   if(gm_map_follow||gm_map_clon<=lon0){printf("FAIL pan\n");fails++;}else printf("ok pan: centre moved east by %d udeg, follow off\n",gm_map_clon-lon0);}
  /* zoom buttons and recentre */
  {int z=gm_map_zoom;gm_map_tap(750,90);gm_map_tap(750,150);gm_map_tap(750,150);gm_map_tap(750,210);
   if(gm_map_zoom!=z-1||!gm_map_follow){printf("FAIL buttons (zoom %d->%d follow %d)\n",z,gm_map_zoom,gm_map_follow);fails++;}else printf("ok buttons: +, -, -, re-centre\n");}
  printf(fails?"FAILED\n":"ALL PASS\n");return fails!=0;}
 return 2;}

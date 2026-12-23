#include "nav-theme.c"
#define label gm_map_text
/* Offline navigation tab. Offline OpenStreetMap roads from an AZMAP file
 * (analysis/navigation/azmap/build_azmap.py): \DiskB\Maps\*.azmap on the USB stick,
 * else \DiskA3\GMarket\Maps\*.azmap. The car follows the position from the factory
 * GPS service (ui/gps-feed.c). North up; drag to pan; +/- zoom; the target button
 * goes back to following the car. Offline routing uses the companion .azroute file.
 *
 * File: header 'AZMP' v1, bbox in microdegrees, names block, per level (tile size in
 * microdegrees, index offset/count); index rows (key=ty<<16|tx, offset, zsize)
 * sorted by key; tiles are zlib: u16 n_lines, lines (u8 class, u24 name id,
 * varint n, zigzag-varint deltas in tile units 0..4095), u16 n_areas, areas. */
extern int Polyline(H,const void*,int);
extern void*VirtualAlloc(void*,U32,U32,U32);
#define GM_MAP_Y0 0
#define GM_MAP_H (GM_NAV_TOP-GM_MAP_Y0)          /* full map frame above the native footer */
#define GM_MAP_W 800
#define GM_MAP_CACHE_TILES 18          /* 18 x 128 KB = 2.3 MB (fits cleanly in ~7 MB free WinCE RAM) */
#define GM_MAP_TILE_RAW (128u*1024u)
#define GM_MAP_ZBUF (128u*1024u)        /* largest compressed Georgia tile: 89 KB */
#define GM_MAP_PTS 4096
typedef struct{U32 key,off,zsize;}GM_MAP_ROW;
typedef struct{U32 size;GM_MAP_ROW*rows;U32 count;}GM_MAP_LEVEL;
typedef struct{U32 tag,used;U32 len;unsigned char*raw;}GM_MAP_SLOT;   /* tag = level<<28|key+1 */
static H gm_map_file;static int gm_map_tried,gm_map_ok;static U32 gm_map_err;static W gm_map_path[260];
static int gm_map_minlat,gm_map_minlon,gm_map_maxlat,gm_map_maxlon;static GM_MAP_LEVEL gm_map_lv[4];static U32 gm_map_nlevels;
static U32 gm_map_names_off,gm_map_names_len,gm_map_names_count;static char*gm_map_names;static U32*gm_map_name_at;static int gm_map_names_state;
static unsigned char*gm_map_zbuf;static GM_MAP_SLOT gm_map_slot[GM_MAP_CACHE_TILES];static U32 gm_map_clock;
/* Building 38300, 215 Avenue of the States, Fort Gordon. Initial viewport only;
 * a satellite fix replaces it through the ordinary GPS follow path. */
#define GM_MAP_START_LAT 33409615
#define GM_MAP_START_LON (-82133438)
static int gm_map_clat=GM_MAP_START_LAT,gm_map_clon=GM_MAP_START_LON,gm_map_zoom=9,gm_map_follow=1;
static const int gm_map_span[]={6400000,3200000,1600000,800000,400000,200000,100000,50000,25000,12500,6250};   /* microdegrees of longitude across 800 px */
#define GM_MAP_ZOOMS ((int)(sizeof gm_map_span/sizeof gm_map_span[0]))
static CACHE gm_map_cache;static int gm_map_dirty=1,gm_map_r_lat,gm_map_r_lon,gm_map_r_zoom=-1;static U32 gm_map_render_ms,gm_map_render_tiles;
static int gm_map_down,gm_map_drag,gm_map_px0,gm_map_py0,gm_map_lat0,gm_map_lon0;
static W gm_map_street[64];static int gm_map_street_kind=-1;
/* ui/nav-route.c (included further down) */
static W gm_route_dest_name[128];static int gm_favorites_open,gm_srch_open;
static void gm_srch_close(void);
static int gm_route_active,gm_route_dest_lat,gm_route_dest_lon,gm_route_need_reroute;static U32 gm_route_at,gm_route_off_count,gm_route_reroute_at,gm_route_reroute_note_until;
static int gm_route_in_roundabout(U32 pt);
static void gm_route_progress(int lat,int lon);static void gm_route_progress_ex(int lat,int lon,int heading,int speed10);
static int gm_route_start(int slat,int slon,int dlat,int dlon);static int gm_route_start_headed(int slat,int slon,int dlat,int dlon,int heading);
static int gm_map_car_lat3,gm_map_car_lon3,gm_map_car_head,gm_map_last_seq=-1;   /* 2.0.24: smoothed + snapped car */
static int gm_map_tgt_lat,gm_map_tgt_lon,gm_map_tgt_head,gm_map_vel_lat,gm_map_vel_lon,gm_map_vis_valid;
static U32 gm_map_fix_tick,gm_map_smooth_tick,gm_map_draw_tick;
static int gm_map_3d,gm_map_cam=2,gm_map_heading,gm_map_r3_lat,gm_map_r3_lon,gm_map_r3_head=-999,gm_map_r3_cam=-1,gm_aerial_visible,gm_aerial_pending,gm_map_shader=1;   /* 2.0.21 3D chase view + 3D vector shader enabled by default */
static int gm_map_read_at(U32 off,void*dst,U32 n){U32 got=0;if(SetFilePointer(gm_map_file,(int)off,0,0)==0xffffffffu)return 0;return ReadFile(gm_map_file,dst,n,&got,0)&&got==n;}
static U32 gm_map_le32(const unsigned char*p){return (U32)p[0]|(U32)p[1]<<8|(U32)p[2]<<16|(U32)p[3]<<24;}
static void*gm_map_alloc(U32 n){return VirtualAlloc(0,(n+4095u)&~4095u,0x3000,4);}
/* first *.azmap in dir (dir ends with a backslash) */
static int gm_map_open_path(const W*dir){GM_STORAGE_FIND f;H h;W pat[260];U32 i=0,k;static const W*star=L("*.azmap");
 for(;dir[i]&&i<200;i++)pat[i]=gm_map_path[i]=dir[i];for(k=0;star[k];k++)pat[i+k]=star[k];pat[i+k]=0;
 h=FindFirstFileW(pat,&f);if(h==(H)0xffffffffu)return 0;FindClose(h);
 for(k=0;f.name[k]&&i+k<258;k++)gm_map_path[i+k]=f.name[k];gm_map_path[i+k]=0;
 gm_map_file=CreateFileW(gm_map_path,0x80000000u,1,0,3,0x80,0);if(gm_map_file==(H)0xffffffffu){gm_map_file=0;return 0;}return 1;}
static int gm_map_open(void){unsigned char h[36+12*4];U32 L,i;
 if(gm_map_tried)return gm_map_ok;gm_map_tried=1;
 if(!gm_map_open_path(L("\\DiskB\\Maps\\"))&&!gm_map_open_path(L("\\DiskA3\\GMarket\\Maps\\"))){gm_map_file=0;gm_map_err=1;return 0;}
 if(!gm_map_read_at(0,h,36)||h[0]!='A'||h[1]!='Z'||h[2]!='M'||h[3]!='P'||((h[4]|h[5]<<8)!=1&&(h[4]|h[5]<<8)!=2)){gm_map_err=2;return 0;}
 gm_map_nlevels=h[6]|h[7]<<8;if(!gm_map_nlevels||gm_map_nlevels>4||!gm_map_read_at(36,h+36,12*gm_map_nlevels)){gm_map_err=2;return 0;}
 gm_map_minlat=(int)gm_map_le32(h+8);gm_map_minlon=(int)gm_map_le32(h+12);gm_map_maxlat=(int)gm_map_le32(h+16);gm_map_maxlon=(int)gm_map_le32(h+20);
 gm_map_names_off=gm_map_le32(h+24);gm_map_names_len=gm_map_le32(h+28);gm_map_names_count=gm_map_le32(h+32);
 for(L=0;L<gm_map_nlevels;L++){U32 off=gm_map_le32(h+40+12*L),n=gm_map_le32(h+44+12*L);GM_MAP_LEVEL*v=&gm_map_lv[L];
  v->size=gm_map_le32(h+36+12*L);v->count=n;if(!v->size||n>2000000u){gm_map_err=2;return 0;}
  v->rows=(GM_MAP_ROW*)gm_map_alloc(n*12+16);if(!v->rows||!gm_map_read_at(off,v->rows,n*12)){gm_map_err=3;return 0;}}
 gm_map_zbuf=(unsigned char*)gm_map_alloc(GM_MAP_ZBUF);if(!gm_map_zbuf){gm_map_err=3;return 0;}
 for(i=0;i<GM_MAP_CACHE_TILES;i++){gm_map_slot[i].raw=(unsigned char*)gm_map_alloc(GM_MAP_TILE_RAW);if(!gm_map_slot[i].raw){gm_map_err=3;return 0;}}
 /* Keep the requested initial location when it is covered by this map. */
 if(gm_map_clat<gm_map_minlat||gm_map_clat>gm_map_maxlat||gm_map_clon<gm_map_minlon||gm_map_clon>gm_map_maxlon){gm_map_clat=(gm_map_minlat+gm_map_maxlat)/2;gm_map_clon=(gm_map_minlon+gm_map_maxlon)/2;}gm_map_ok=1;return 1;}
/* decoded tile, or 0 (no tile here / read or inflate error) */
static GM_MAP_SLOT*gm_map_tile(U32 L,int ty,int tx){GM_MAP_LEVEL*v=&gm_map_lv[L];U32 key,lo=0,hi=v->count,tag,i,best=0;GM_MAP_ROW*r=0;int n;
 if(ty<0||tx<0||ty>65535||tx>65535)return 0;key=(U32)ty<<16|(U32)tx;tag=(L<<28|key)+1u;
 for(i=0;i<GM_MAP_CACHE_TILES;i++)if(gm_map_slot[i].tag==tag){gm_map_slot[i].used=++gm_map_clock;return gm_map_slot[i].len?&gm_map_slot[i]:0;}
 while(lo<hi){U32 mid=(lo+hi)/2;if(v->rows[mid].key<key)lo=mid+1;else hi=mid;}
 if(lo<v->count&&v->rows[lo].key==key)r=&v->rows[lo];
 for(i=1;i<GM_MAP_CACHE_TILES;i++)if(gm_map_slot[i].used<gm_map_slot[best].used)best=i;
 gm_map_slot[best].tag=tag;gm_map_slot[best].used=++gm_map_clock;gm_map_slot[best].len=0;
 if(!r)return 0;   /* empty tile (remembered, so no new search) */
 if(r->zsize>GM_MAP_ZBUF||!gm_map_read_at(r->off,gm_map_zbuf,r->zsize))return 0;
 n=gm_inflate_zlib(gm_map_zbuf,r->zsize,gm_map_slot[best].raw,GM_MAP_TILE_RAW);if(n<4)return 0;
 gm_map_slot[best].len=(U32)n;return &gm_map_slot[best];}
static U32 gm_map_varint(const unsigned char*b,U32*p,U32 end){U32 v=0,sh=0;while(*p<end&&sh<35){unsigned char c=b[(*p)++];v|=(U32)(c&0x7f)<<sh;sh+=7;if(c<0x80)break;}return v;}
static int gm_map_unzz(U32 v){return (int)(v>>1)^-(int)(v&1);}
/* Q14 cosine of whole degrees 0..90 */
static const unsigned short gm_map_cos[91]={16384,16382,16374,16362,16344,16322,16294,16262,16225,16182,16135,16083,16026,15964,15897,15826,15749,15668,15582,15491,15396,15296,15191,15082,14968,14849,14726,14598,14466,14330,14189,14044,13894,13741,13583,13421,13255,13085,12911,12733,12551,12365,12176,11982,11786,11585,11381,11174,10963,10749,10531,10311,10087,9860,9630,9397,9162,8923,8682,8438,8192,7943,7692,7438,7182,6924,6664,6402,6138,5872,5604,5334,5063,4790,4516,4240,3964,3686,3406,3126,2845,2563,2280,1997,1713,1428,1143,857,572,286,0};
typedef struct{int clat,clon,span,cosq,level;U32 size;}GM_MAP_VIEW;
static void gm_route_draw2d(H dc,const GM_MAP_VIEW*v);
static void gm_map_view(GM_MAP_VIEW*v,int clat,int clon,int zoom){int d=clat<0?-clat/1000000:clat/1000000;
 v->clat=clat;v->clon=clon;v->span=gm_map_span[zoom];v->cosq=gm_map_cos[d>89?89:d];
 v->level=v->span>=800000?0:v->span>50000?1:2;   /* at most ~30 tiles in view at any zoom */if((U32)v->level>=gm_map_nlevels)v->level=(int)gm_map_nlevels-1;v->size=gm_map_lv[v->level].size;}
static int gm_map_sx(const GM_MAP_VIEW*v,int lon){long long d=(long long)(lon-v->clon)*GM_MAP_W/v->span+GM_MAP_W/2;return d<-20000?-20000:d>20000?20000:(int)d;}
static int gm_map_sy(const GM_MAP_VIEW*v,int lat){long long d=GM_MAP_H/2-(long long)(lat-v->clat)*GM_MAP_W*16384/((long long)v->span*v->cosq);return d<-20000?-20000:d>20000?20000:(int)d;}
static int gm_map_lat_of(const GM_MAP_VIEW*v,int sy){return v->clat-(int)((long long)(sy-GM_MAP_H/2)*v->span*v->cosq/((long long)GM_MAP_W*16384));}
static int gm_map_lon_of(const GM_MAP_VIEW*v,int sx){return v->clon+(int)((long long)(sx-GM_MAP_W/2)*v->span/GM_MAP_W);}
/* decode one shape's points to screen coordinates; returns count */
static int gm_map_points(const GM_MAP_VIEW*v,const unsigned char*b,U32*p,U32 end,int ty,int tx,POINT*out){U32 n=gm_map_varint(b,p,end),i;int x=0,y=0,k=0;
 long long ox=(long long)gm_map_minlon+(long long)tx*v->size,oy=(long long)gm_map_minlat+(long long)ty*v->size;
 for(i=0;i<n&&*p<end;i++){x+=gm_map_unzz(gm_map_varint(b,p,end));y+=gm_map_unzz(gm_map_varint(b,p,end));
  if(k<GM_MAP_PTS){out[k].x=gm_map_sx(v,(int)(ox+(((long long)x*v->size)>>12)));out[k].y=gm_map_sy(v,(int)(oy+(((long long)y*v->size)>>12)));k++;}}
 return k;}
/* skip shapes entirely off the picture (most of the margin tiles) */
static int gm_map_onscreen(const POINT*p,int n){long x0=p[0].x,x1=x0,y0=p[0].y,y1=y0;int i;for(i=1;i<n;i++){if(p[i].x<x0)x0=p[i].x;if(p[i].x>x1)x1=p[i].x;if(p[i].y<y0)y0=p[i].y;if(p[i].y>y1)y1=p[i].y;}
 return x1>=-12&&x0<=GM_MAP_W+12&&y1>=-12&&y0<=GM_MAP_H+12;}
/* class -> fill, casing, width at street level (same palette as the PC previews). COLORREF is 0x00BBGGRR. */
#define GM_MAP_RGB(r,g,b) ((U32)(r)|((U32)(g)<<8)|((U32)(b)<<16))
/* 2.0.22 palette (v2 map files): roads 0-8, 9 railway, 10 river, 11 stream */
#define GM_MAP_CLASSES 13   /* 12 = the active route (never in map files) */
static const U32 gm_map_fill[GM_MAP_CLASSES]={GM_MAP_RGB(123,136,140),GM_MAP_RGB(123,136,140),GM_MAP_RGB(123,136,140),GM_MAP_RGB(123,136,140),GM_MAP_RGB(123,136,140),GM_MAP_RGB(123,136,140),
 GM_MAP_RGB(123,136,140),GM_MAP_RGB(123,136,140),GM_MAP_RGB(123,136,140),GM_MAP_RGB(150,148,160),GM_MAP_RGB(122,182,236),GM_MAP_RGB(142,194,240),GM_MAP_RGB(41,98,255)};
static const U32 gm_map_edge[GM_MAP_CLASSES]={GM_MAP_RGB(84,104,111),GM_MAP_RGB(84,104,111),GM_MAP_RGB(84,104,111),GM_MAP_RGB(84,104,111),GM_MAP_RGB(84,104,111),GM_MAP_RGB(84,104,111),
 GM_MAP_RGB(84,104,111),GM_MAP_RGB(84,104,111),GM_MAP_RGB(84,104,111),GM_MAP_RGB(110,108,120),GM_MAP_RGB(96,160,220),GM_MAP_RGB(110,170,226),GM_MAP_RGB(255,255,255)};
static const unsigned char gm_map_width[GM_MAP_CLASSES]={10,6,9,6,8,7,6,5,3,2,6,2,7};
/* area kinds 1 water 2 park 3 wood 4 residential 5 commercial 6 industrial 7 grass/farm 8 building, drawn in this order */
static const unsigned char gm_map_area_order[9]={7,4,5,6,3,2,1,9,8};
static U32 gm_map_area_color(int kind){static const U32 c[10]={0,GM_MAP_RGB(150,200,240),GM_MAP_RGB(188,226,176),GM_MAP_RGB(170,210,158),GM_MAP_RGB(236,230,221),GM_MAP_RGB(247,226,224),GM_MAP_RGB(232,226,240),GM_MAP_RGB(222,238,206),GM_MAP_RGB(226,219,210),GM_MAP_RGB(166,175,173)};if(gm_map_style){if(kind==9)return gm_theme(GM_T_PARKING);if(kind==8)return gm_theme(GM_T_ROOF);if(kind==1)return gm_map_style==2?rgb(47,85,104):rgb(174,210,220);if(kind==2||kind==3||kind==7)return gm_map_style==2?rgb(44,73,63):kind==3?rgb(203,222,194):rgb(219,232,207);return gm_theme(GM_T_GROUND);}return kind>0&&kind<10?c[kind]:GM_MAP_RGB(220,220,220);}
static int gm_map_names_load(void);
/* 2D street labels: one per name, no overlaps (grid of 50x22 px cells) */
#define GM_MAP_LABELS 40
static void gm_map_labels(H dc,const GM_MAP_VIEW*v,int t0y,int t1y,int t0x,int t1x){static POINT pts[GM_MAP_PTS];static unsigned char used[GM_MAP_H/22+1][GM_MAP_W/50+1];static U32 done[GM_MAP_LABELS];
 int ty,tx,nlab=0,maxcls=v->level==2?8:v->level==1?5:2;{unsigned char*u=&used[0][0];U32 q;for(q=0;q<sizeof used;q++)u[q]=0;}
 if(!gm_map_names_load())return;
 for(ty=t0y;ty<=t1y&&nlab<GM_MAP_LABELS;ty++)for(tx=t0x;tx<=t1x&&nlab<GM_MAP_LABELS;tx++){GM_MAP_SLOT*s=gm_map_tile((U32)v->level,ty,tx);const unsigned char*b;U32 p=2,end,nl,i;
  if(!s)continue;b=s->raw;end=s->len;nl=b[0]|b[1]<<8;
  for(i=0;i<nl&&p+4<=end&&nlab<GM_MAP_LABELS;i++){int c=b[p],n,k,best=-1;long long bl=0;U32 nid=b[p+1]|(U32)b[p+2]<<8|(U32)b[p+3]<<16;p+=4;
   if(c>maxcls||nid>=gm_map_names_count){U32 cnt=gm_map_varint(b,&p,end),q;for(q=0;q<cnt*2&&p<end;q++)gm_map_varint(b,&p,end);continue;}
   n=gm_map_points(v,b,&p,end,ty,tx,pts);
   for(k=0;k+1<n;k++){long long dx=pts[k+1].x-pts[k].x,dy=pts[k+1].y-pts[k].y,l=dx*dx+dy*dy;if(l>bl){bl=l;best=k;}}
   if(best<0||bl<90*90)continue;
   {int cx=(int)(pts[best].x+pts[best+1].x)/2,cy=(int)(pts[best].y+pts[best+1].y)/2,gx,gy,g0,g1,q,dup=0;const char*s8;W w[48];int wl=0;
    if(cx<60||cx>GM_MAP_W-120||cy<14||cy>GM_MAP_H-60)continue;
    for(q=0;q<nlab;q++)if(done[q]==nid)dup=1;if(dup)continue;
    s8=gm_map_names+gm_map_name_at[nid];while(s8[wl]&&wl<47){w[wl]=(W)(unsigned char)s8[wl];wl++;}w[wl]=0;
    g0=(cx-wl*4)/50;g1=(cx+wl*4)/50;gy=cy/22;if(g0<0)g0=0;if(g1>GM_MAP_W/50)g1=GM_MAP_W/50;
    for(gx=g0;gx<=g1;gx++)if(used[gy][gx])dup=1;if(dup)continue;
    for(gx=g0;gx<=g1;gx++)used[gy][gx]=1;done[nlab++]=nid;
    {U32 halo=gm_aerial_visible?GM_MAP_RGB(18,26,32):GM_MAP_RGB(255,255,255);
     U32 ink=gm_aerial_visible?GM_MAP_RGB(252,254,255):gm_map_style?gm_theme(GM_T_INK):GM_MAP_RGB(70,64,60);
     label(dc,w,cx-wl*4-1,cy-10,wl*8+2,20,13,halo,1);label(dc,w,cx-wl*4+1,cy-10,wl*8+2,20,13,halo,1);
     label(dc,w,cx-wl*4,cy-11,wl*8,20,13,halo,1);label(dc,w,cx-wl*4,cy-9,wl*8,20,13,halo,1);
     label(dc,w,cx-wl*4,cy-10,wl*8,20,13,ink,1);}}}}}
static int gm_aerial_covers2d(const GM_MAP_VIEW*v);
static int gm_aerial_draw2d(H dc,const GM_MAP_VIEW*v,int full_cover);
static void gm_places_draw2d(H dc,const GM_MAP_VIEW*v);
static void gm_map_draw_tiles(H dc,const GM_MAP_VIEW*v){static POINT pts[GM_MAP_PTS];int t0y,t1y,t0x,t1x,ty,tx,pass,cls,lat0,lat1,lon0,lon1,ak,aero_full;U32 tiles=0;
 int scale=v->level==0?40:v->level==1?60:100;H pen,old;
 lat0=gm_map_lat_of(v,GM_MAP_H);lat1=gm_map_lat_of(v,0);lon0=gm_map_lon_of(v,0);lon1=gm_map_lon_of(v,GM_MAP_W);
 t0y=(int)(((long long)lat0-gm_map_minlat)/(long long)v->size)-1;t1y=(int)(((long long)lat1-gm_map_minlat)/(long long)v->size)+1;
 t0x=(int)(((long long)lon0-gm_map_minlon)/(long long)v->size)-1;t1x=(int)(((long long)lon1-gm_map_minlon)/(long long)v->size)+1;
 if(t1y-t0y>40||t1x-t0x>40)return;   /* never more than ~1600 tile visits */
 aero_full=gm_aerial_covers2d(v);
 if(!aero_full){
 /* areas, one kind at a time (land use under parks under water under buildings) */
 for(ak=0;ak<9;ak++){int want=gm_map_area_order[ak];U32 col=gm_map_area_color(want);H br=CreateSolidBrush(col),pn=CreatePen(0,1,want==8?GM_MAP_RGB(204,195,184):col),ob=0,op=0;
  if(!br||!pn){if(br)DeleteObject(br);if(pn)DeleteObject(pn);continue;}ob=SelectObject(dc,br);op=SelectObject(dc,pn);
  for(ty=t0y;ty<=t1y;ty++)for(tx=t0x;tx<=t1x;tx++){GM_MAP_SLOT*s=gm_map_tile((U32)v->level,ty,tx);const unsigned char*b;U32 p=2,end,nl,i;
   if(!s)continue;b=s->raw;end=s->len;nl=b[0]|b[1]<<8;if(!ak)tiles++;
   for(i=0;i<nl&&p+4<=end;i++){U32 cnt,k;p+=4;cnt=gm_map_varint(b,&p,end);for(k=0;k<cnt*2&&p<end;k++)gm_map_varint(b,&p,end);}
   if(p+2<=end){U32 na=b[p]|b[p+1]<<8,k;p+=2;
    for(k=0;k<na&&p<end;k++){int kind=b[p++];
     if(kind!=want){U32 cnt=gm_map_varint(b,&p,end),q;for(q=0;q<cnt*2&&p<end;q++)gm_map_varint(b,&p,end);continue;}
     {int n=gm_map_points(v,b,&p,end,ty,tx,pts);if(n>=3&&gm_map_onscreen(pts,n))Polygon(dc,pts,n);}}}}
  SelectObject(dc,op);SelectObject(dc,ob);DeleteObject(br);DeleteObject(pn);}
 /* lines: 11 stream, 10 river, 9 rail (one pass), then road casings, road fills, and 2D hardball centerlines */
 for(pass=0;pass<4;pass++)for(cls=pass==0?11:pass==3?6:8;pass==0?cls>=9:cls>=0;cls--){
  int w=gm_map_width[cls]*scale/100;if(w<1)w=1;
  if((pass==1||pass==3)&&v->level<2)continue;   /* casings & yellow centerlines only at street level */
  if(pass==3&&!gm_map_style)continue;
  {U32 col=pass==1?gm_map_edge[cls]:gm_map_fill[cls];
   int pw=pass==1?w+(gm_map_style?2:2):pass==3?1:w;
   if(pass==3)col=gm_map_style==2?GM_MAP_RGB(218,178,68):GM_MAP_RGB(246,202,58);
   else if(gm_map_style&&cls<9)col=cls==8?gm_theme(pass==1?GM_T_BORDER:GM_T_PARKING):gm_theme(pass==1?GM_T_ROAD_EDGE:GM_T_ROAD);
   pen=CreatePen(0,pw,col);}if(!pen)continue;old=SelectObject(dc,pen);
  for(ty=t0y;ty<=t1y;ty++)for(tx=t0x;tx<=t1x;tx++){GM_MAP_SLOT*s=gm_map_tile((U32)v->level,ty,tx);const unsigned char*b;U32 p=2,end,nl,i;
   if(!s)continue;b=s->raw;end=s->len;nl=b[0]|b[1]<<8;
   for(i=0;i<nl&&p+4<=end;i++){int c=b[p];int n;p+=4;
    if(c!=cls){U32 cnt=gm_map_varint(b,&p,end),k;for(k=0;k<cnt*2&&p<end;k++)gm_map_varint(b,&p,end);continue;}
    n=gm_map_points(v,b,&p,end,ty,tx,pts);if(n>=2&&gm_map_onscreen(pts,n))Polyline(dc,pts,n);}}
  SelectObject(dc,old);DeleteObject(pen);}
 } else tiles=1;
 gm_aerial_draw2d(dc,v,aero_full);
 if(v->level>=1)gm_map_labels(dc,v,t0y,t1y,t0x,t1x);
 gm_places_draw2d(dc,v);
 gm_route_draw2d(dc,v);
 gm_map_render_tiles=tiles;}
/* names: loaded on first use (about 2.6 MB) */
static int gm_map_names_load(void){unsigned char*z;U32 n,i,k;int got;
 if(gm_map_names_state)return gm_map_names_state>0;gm_map_names_state=-1;
 if(!gm_map_names_len||gm_map_names_count>4000000u)return 0;z=(unsigned char*)gm_map_alloc(gm_map_names_len);if(!z||!gm_map_read_at(gm_map_names_off,z,gm_map_names_len))return 0;
 n=gm_map_names_len*6+65536;gm_map_names=(char*)gm_map_alloc(n);gm_map_name_at=(U32*)gm_map_alloc(gm_map_names_count*4+4);if(!gm_map_names||!gm_map_name_at)return 0;
 got=gm_inflate_zlib(z,gm_map_names_len,(unsigned char*)gm_map_names,n-1);if(got<0)return 0;gm_map_names[got]=0;
 gm_map_name_at[0]=0;for(i=0,k=1;i<(U32)got&&k<gm_map_names_count;i++)if(!gm_map_names[i])gm_map_name_at[k++]=i+1;
 gm_map_names_state=1;return 1;}
/* 2.0.22: snap to road. Nearest road (classes 0-8) within ~30 m of lat/lon at street level;
 * when moving, roads whose direction is far from the heading cost extra. Gives the point on
 * the road, the road's direction closest to the heading (degrees), and the street name. */
static int gm_map_snap_lat,gm_map_snap_lon,gm_map_snap_head,gm_map_snapped;
static int gm_map_atan_deg(long long y,long long x){   /* degrees 0..359 of the vector (x east, y north), clockwise from north */
 long long ax=x<0?-x:x,ay=y<0?-y:y;int a;if(!ax&&!ay)return 0;
 a=ay>=ax?(int)(ax*45/ay):90-(int)(ay*45/ax);   /* angle from north, tan a = ax/ay: rough fit, then refine with the table */
 {int best=a,d;long long be=-1;for(d=a-8;d<=a+8;d++){int dd=d<0?0:d>90?90:d;long long e=ax*gm_map_cos[dd]-ay*gm_map_cos[90-dd];if(e<0)e=-e;if(be<0||e<be){be=e;best=dd;}}a=best;}
 if(x>=0&&y>=0)return a;if(x>=0&&y<0)return 180-a;if(x<0&&y<0)return 180+a;return (360-a)%360;}
static int gm_map_sin(int deg);static int gm_map_cosd(int deg);
static void gm_map_snap_to(int lat,int lon,int heading);
static void gm_map_find_street(int lat,int lon){gm_map_snap_to(lat,lon,-1);}
static void gm_map_snap_to(int lat,int lon,int heading){int ty,tx,dy,dx,cosq;long long best=-1;U32 best_name=0xffffff;U32 size;
 gm_map_street[0]=0;gm_map_street_kind=-1;gm_map_snapped=0;if(gm_map_nlevels<3)return;size=gm_map_lv[2].size;
 {int d=lat<0?-lat/1000000:lat/1000000;cosq=gm_map_cos[d>89?89:d];}
 ty=(int)(((long long)lat-gm_map_minlat)/(long long)size);tx=(int)(((long long)lon-gm_map_minlon)/(long long)size);
 for(dy=-1;dy<=1;dy++)for(dx=-1;dx<=1;dx++){GM_MAP_SLOT*s=gm_map_tile(2,ty+dy,tx+dx);const unsigned char*b;U32 p=2,end,nl,i;long long ox,oy;
  if(!s)continue;b=s->raw;end=s->len;nl=b[0]|b[1]<<8;ox=(long long)gm_map_minlon+(long long)(tx+dx)*size;oy=(long long)gm_map_minlat+(long long)(ty+dy)*size;
  for(i=0;i<nl&&p+4<=end;i++){int c=b[p],x=0,y=0;U32 nid=b[p+1]|(U32)b[p+2]<<8|(U32)b[p+3]<<16,n,j;long long px=0,py=0;p+=4;n=gm_map_varint(b,&p,end);
   for(j=0;j<n&&p<end;j++){long long ex,ey;x+=gm_map_unzz(gm_map_varint(b,&p,end));y+=gm_map_unzz(gm_map_varint(b,&p,end));
    /* local decimetres around (lat,lon): east = ex, north = ey (Q14 shift, no 64-bit div) */
    {long long cm=(18239LL*cosq)>>14;
     ex=(((ox+((long long)x*size>>12))-lon)*cm)>>14;ey=(((oy+((long long)y*size>>12))-lat)*18111LL)>>14;}
    if(j&&c<=8){long long sx=ex-px,sy=ey-py,l2=sx*sx+sy*sy,tt,qx,qy,d;int dirh=-1,pen=0;
     tt=l2?(-px*sx-py*sy)*1024/l2:0;if(tt<0)tt=0;if(tt>1024)tt=1024;qx=px+((sx*tt)>>10);qy=py+((sy*tt)>>10);d=qx*qx+qy*qy;
     if(d<300*300){dirh=gm_map_atan_deg(sy,sx);
      if(heading>=0){int dh=dirh-heading;dh=((dh%360)+540)%360-180;if(dh<0)dh=-dh;if(dh>90){dirh=(dirh+180)%360;dh=180-dh;}pen=dh*dh*4;}   /* (dm^2) wrong-direction penalty */
      if(c==8)pen+=140*140; /* prefer actual roads over adjacent parking aisles when both are close */
      if(best<0||d+pen<best){best=d+pen;best_name=nid;gm_map_street_kind=c;gm_map_snap_lat=lat+(int)(qy*10000/11054);gm_map_snap_lon=lon+(int)(qx*10000LL*16384/(11132LL*cosq));gm_map_snap_head=dirh;gm_map_snapped=1;}}}
    px=ex;py=ey;}}}
 if(gm_map_snapped&&heading>=0&&gm_map_street_kind>=2&&gm_map_street_kind<=7&&!(gm_route_active&&gm_route_in_roundabout(gm_route_at))){
  /* Center the vehicle in the US right-hand lane of travel (+1.6 m right of OSM centerline). */
  long long re=((long long)16*gm_map_cosd(gm_map_snap_head))>>14;
  long long rn=-(((long long)16*gm_map_sin(gm_map_snap_head))>>14);
  gm_map_snap_lat+=(int)(rn*10000/11054);
  gm_map_snap_lon+=(int)(re*10000LL*16384/(11132LL*cosq));
 }
 if(!gm_map_snapped||best_name>=gm_map_names_count||!gm_map_names_load())return;
 {const char*s=gm_map_names+gm_map_name_at[best_name];int i=0;while(s[i]&&i<63){gm_map_street[i]=(W)(unsigned char)s[i];i++;}gm_map_street[i]=0;}}
static int gm_map_have_fix(void){return gm_gps_state==GM_GPS_LIVE&&gm_gps_fix>=1&&gm_gps_lat36&&gm_gps_lon36;}
static int gm_map_car_lat(void){return (int)((long long)gm_gps_lat36*10/36);}   /* 1/3,600,000 deg -> microdegrees */
static int gm_map_car_lon(void){return (int)((long long)gm_gps_lon36*10/36);}
static void gm_map_open_page(void){gm_map_open();gm_map_follow=1;gm_map_dirty=1;}
/* called every UI tick on the map page: 1 = redraw */
static void gm_car_animate(U32 now);
static int gm_map_last_mph=-2,gm_map_last_clk=-2;
static int gm_map_speed_mph(void);static int gm_map_clock_key(void);
static int gm_map_poll(void){GM_MAP_VIEW v;int lat,lon,mph,clk,mph_chg=0;U32 now=GetTickCount();
 if(!gm_map_ok||gm_srch_open)return 0;
 mph=gm_map_speed_mph();if(mph!=gm_map_last_mph){gm_map_last_mph=mph;mph_chg=1;}
 clk=gm_map_clock_key();if(clk!=gm_map_last_clk){gm_map_last_clk=clk;mph_chg=1;}
 /* new GPS data: snap to road, update velocity for smooth interpolation, and check wrong-way/off-route */
 if(gm_map_have_fix()&&(int)gm_gps_seq_seen!=gm_map_last_seq){
  int moving=gm_gps_speed10>=12,gh=((gm_gps_heading10/10)%360+360)%360,nlat,nlon,nhead=gm_map_tgt_head;
  U32 fdt=gm_map_fix_tick?(U32)(now-gm_map_fix_tick):0;
  gm_map_last_seq=(int)gm_gps_seq_seen;
  gm_map_snap_to(gm_map_car_lat(),gm_map_car_lon(),moving?gh:gm_map_car_head);
  if(gm_map_snapped){nlat=gm_map_snap_lat;nlon=gm_map_snap_lon;if(moving||!gm_map_vis_valid)nhead=gm_map_snap_head;}
  else{nlat=gm_map_car_lat();nlon=gm_map_car_lon();if(moving)nhead=gh;}
  if(gm_map_vis_valid&&moving&&fdt>=50u&&fdt<=1200u){
   long long vla=(long long)(nlat-gm_map_tgt_lat)*1000/(long long)fdt;
   long long vlo=(long long)(nlon-gm_map_tgt_lon)*1000/(long long)fdt;
   if(vla>-500&&vla<500&&vlo>-600&&vlo<600){gm_map_vel_lat=(int)vla;gm_map_vel_lon=(int)vlo;}
   else{gm_map_vel_lat=gm_map_vel_lon=0;}
  }else{gm_map_vel_lat=gm_map_vel_lon=0;}
  gm_map_tgt_lat=nlat;gm_map_tgt_lon=nlon;gm_map_tgt_head=nhead;gm_map_fix_tick=now;
  {int jla=nlat-gm_map_car_lat3,jlo=nlon-gm_map_car_lon3;if(jla<0)jla=-jla;if(jlo<0)jlo=-jlo;
   if(!gm_map_vis_valid||jla>800||jlo>800){gm_map_car_lat3=nlat;gm_map_car_lon3=nlon;gm_map_car_head=nhead;gm_map_vis_valid=1;gm_map_dirty=1;}}
  if(gm_route_active){
   gm_route_progress_ex(nlat,nlon,moving?gh:nhead,gm_gps_speed10);gm_map_dirty=1;
   if(gm_route_need_reroute&&(!gm_route_reroute_at||(U32)(now-gm_route_reroute_at)>=4000u)){
    gm_route_reroute_at=now|1u;
    if(gm_route_start_headed(nlat,nlon,gm_route_dest_lat,gm_route_dest_lon,moving?gh:-1)){
     gm_route_reroute_note_until=now+3500u;controller_status=L("Rerouted.");gm_ui_sound(GM_SFX_TICK);
    }
   }
  }
 }
 /* Smooth time-based interpolation + short dead-reckoning between 5 Hz fixes */
 if(gm_map_have_fix()&&gm_map_vis_valid){
  U32 dt=gm_map_smooth_tick?(U32)(now-gm_map_smooth_tick):40u;gm_map_smooth_tick=now;
  if(dt>150u)dt=150u;
  if(dt>=12u){
   U32 age=gm_map_fix_tick?(U32)(now-gm_map_fix_tick):0u;if(age>220u)age=220u;
   {int plat=gm_map_tgt_lat+(int)((long long)gm_map_vel_lat*(long long)age/1000);
    int plon=gm_map_tgt_lon+(int)((long long)gm_map_vel_lon*(long long)age/1000);
    int gain=(int)(dt*100u/(dt+80u));if(gain<15)gain=15;if(gain>85)gain=85;
    {int dla=plat-gm_map_car_lat3,dlo=plon-gm_map_car_lon3;
     if(dla){int s=dla*gain/100;if(!s)s=dla>0?1:-1;gm_map_car_lat3+=s;}
     if(dlo){int s=dlo*gain/100;if(!s)s=dlo>0?1:-1;gm_map_car_lon3+=s;}}
    {int dh=((gm_map_tgt_head-gm_map_car_head)%360+540)%360-180;
     if(dh){int s=dh*gain/100;if(!s)s=dh>0?1:-1;gm_map_car_head=((gm_map_car_head+s)%360+360)%360;}}
    {int ch=((gm_map_car_head-gm_map_heading)%360+540)%360-180;
     if(ch){int cgain=(int)(dt*100u/(dt+140u));if(cgain<12)cgain=12;int s=ch*cgain/100;if(!s)s=ch>0?1:-1;gm_map_heading=((gm_map_heading+s)%360+360)%360;}}
   }
  }
 } else {
  int d=((gm_map_car_head-gm_map_heading)%360+540)%360-180;if(d){int step=d*30/100;if(!step)step=d>0?1:-1;gm_map_heading=((gm_map_heading+step)%360+360)%360;}
 }
 gm_car_animate(now);
 if(gm_aerial_pending)gm_map_dirty=1; /* stream remaining satellite tiles progressively across ticks */
 if(gm_map_3d){if(gm_map_have_fix()){gm_map_clat=gm_map_car_lat3;gm_map_clon=gm_map_car_lon3;}
  {int dla=gm_map_clat-gm_map_r3_lat,dlo=gm_map_clon-gm_map_r3_lon,dh=((gm_map_heading-gm_map_r3_head)%360+540)%360-180;if(dla<0)dla=-dla;if(dlo<0)dlo=-dlo;if(dh<0)dh=-dh;
   if(dla>2||dlo>2||dh>=1||gm_map_r3_cam!=gm_map_cam)gm_map_dirty=1;}
  if(gm_map_dirty&&gm_map_draw_tick&&(U32)(now-gm_map_draw_tick)<28u&&gm_map_r3_cam==gm_map_cam)return 0;
  return gm_map_dirty||mph_chg;}
 if(gm_map_follow&&gm_map_have_fix()){lat=gm_map_car_lat3?gm_map_car_lat3:gm_map_car_lat();lon=gm_map_car_lon3?gm_map_car_lon3:gm_map_car_lon();
  if(lat!=gm_map_clat||lon!=gm_map_clon){gm_map_clat=lat;gm_map_clon=lon;gm_map_view(&v,lat,lon,gm_map_zoom);
   if(gm_map_r_zoom!=gm_map_zoom||gm_map_sx(&v,gm_map_r_lon)-GM_MAP_W/2>2||GM_MAP_W/2-gm_map_sx(&v,gm_map_r_lon)>2||gm_map_sy(&v,gm_map_r_lat)-GM_MAP_H/2>2||GM_MAP_H/2-gm_map_sy(&v,gm_map_r_lat)>2)gm_map_dirty=1;
   return 1;}}
 return gm_map_dirty||mph_chg;}
static void gm_map_render(H dc){GM_MAP_VIEW v;U32 t0=GetTickCount();RECT r={0,0,GM_MAP_W,GM_MAP_H};H bg;
 if(!gm_map_cache.dc&&!cache_create(&gm_map_cache,dc,GM_MAP_W,GM_MAP_H))return;
 bg=CreateSolidBrush(gm_map_style?gm_theme(GM_T_GROUND):rgb(244,241,232));if(bg){FillRect(gm_map_cache.dc,&r,bg);DeleteObject(bg);}
 gm_map_view(&v,gm_map_clat,gm_map_clon,gm_map_zoom);gm_map_draw_tiles(gm_map_cache.dc,&v);
 gm_map_r_lat=gm_map_clat;gm_map_r_lon=gm_map_clon;gm_map_r_zoom=gm_map_zoom;gm_map_dirty=0;
 if(!(gm_map_follow&&gm_map_have_fix()))gm_map_find_street(gm_map_clat,gm_map_clon);   /* following: the street comes from the road snap */
 gm_map_render_ms=GetTickCount()-t0;}

/* ---- 2.0.21: 3D chase view. The camera sits behind and above the car, heading up;
 * roads are flat ribbons on the ground, narrower with distance; the K.K.-style Azera
 * (ui/nav-car.h) is drawn on top. Integer maths only. Units: decimetres. ---- */
#include "nav-car.h"
static const short gm_map_cam_pct[5]={55,75,100,140,200};          /* camera distance and height, % */
#define GM_MAP_F 600                                               /* focal length, px (narrow lens: about +-33 degrees) */
#define GM_MAP_HORIZON 60                                          /* in the map picture */
#define GM_MAP_NEAR 40                                             /* dm */
static int gm_map_sin(int deg){deg%=360;if(deg<0)deg+=360;if(deg<=90)return gm_map_cos[90-deg];if(deg<=180)return gm_map_cos[deg-90];if(deg<=270)return -(int)gm_map_cos[270-deg];return -(int)gm_map_cos[deg-270];}
static int gm_map_cosd(int deg){return gm_map_sin(deg+90);}
typedef struct{int lat,lon,cosq,s,c,dist,height;}GM_MAP_CAM;
static void gm_route_draw3d(H dc,const GM_MAP_CAM*k);
static int gm_route_label_clear(const GM_MAP_CAM*k,const RECT*box);
static void gm_route_destination3d(H dc,const GM_MAP_CAM*k);
static void gm_places_draw3d(H dc,const GM_MAP_CAM*k);
/* ground point (microdegrees) -> camera space: r = right, z = depth (dm), zero 64-bit divides! */
static void gm_map_to_cam(const GM_MAP_CAM*k,int lat,int lon,long long*r,long long*z){
 long long dy=((long long)(lat-k->lat)*18111LL)>>14;
 long long dx=((long long)(lon-k->lon)*((18239LL*k->cosq)>>14))>>14;
 long long f=(dx*k->s+dy*k->c)>>14;*r=(dx*k->c-dy*k->s)>>14;*z=f+k->dist;}
/* 4-plane conservative frustum cull for a convex map tile (near/far/left/right, +-33.7 deg lens).
 * Zero divides; skips 3-5 unseen tiles behind/beside the camera before USB load & varint decode! */
static int gm_map_tile_in_frustum(const GM_MAP_CAM*k,int ty,int tx,U32 size,long long max_z){
 int la0=(int)((long long)gm_map_minlat+(long long)ty*size),la1=(int)((long long)la0+size);
 int lo0=(int)((long long)gm_map_minlon+(long long)tx*size),lo1=(int)((long long)lo0+size);
 int c,all_near=1,all_far=1,all_left=1,all_right=1;
 for(c=0;c<4;c++){
  long long r,z,zp;
  gm_map_to_cam(k,(c&2)?la1:la0,(c&1)?lo1:lo0,&r,&z);
  zp=z>0?z:0;
  if(z>=GM_MAP_NEAR-200)all_near=0;
  if(z<=max_z+300)all_far=0;
  if(r*3>=-(zp*2+900))all_left=0;
  if(r*3<=(zp*2+900))all_right=0;
 }
 return !(all_near||all_far||all_left||all_right);
}
static int gm_map_proj_x(const GM_MAP_CAM*k,long long r,long long z){int v;
 if(r>-300000&&r<300000&&z>0&&z<1000000)v=GM_MAP_W/2+(GM_MAP_F*(int)r)/(int)z;
 else{long long lv=GM_MAP_W/2+(long long)GM_MAP_F*r/z;v=lv<-4000?-4000:lv>4000?4000:(int)lv;}
 return v<-4000?-4000:v>4000?4000:v;}
static int gm_map_proj_y(const GM_MAP_CAM*k,long long z){
 return z>0&&z<1000000?GM_MAP_HORIZON+(GM_MAP_F*k->height)/(int)z:GM_MAP_HORIZON+(int)((long long)GM_MAP_F*k->height/z);}
#include "nav-aerial.c"
static const short gm_map_road_dm[GM_MAP_CLASSES]={136,78,120,72,104,92,78,66,38,18,100,26,12};   /* true perspective road widths (dm) */
#define GM_MAP_PENS 48
static U32 gm_car_isqrt(unsigned long long n){unsigned long long r=0,b=1ULL<<62;while(b>n)b>>=2;while(b){if(n>=r+b){n-=r+b;r=(r>>1)+b;}else r>>=1;b>>=2;}return (U32)r;}
#include "nav-surfaces.c"
/* True 3D perspective 6-vertex road capsule quad: zero near-plane shrinking/pinching
 * and seamless overlapping joints around curves & roundabouts.
 * hyb_blend==1 blends directly into the 32-bit aerial DIB via SWAR 37.5%/25% stencil! */
static void gm_map_road_quad3d_ex(H dc,const GM_MAP_CAM*k,long long r0,long long z0,long long r1,long long z1,int cls,int casing,int hyb_blend){
 static int qstyle=-1;static H qbr[2][9],qpn[2][9],shd_br[16],shd_pn[16];static U32 shd_rgb[16];
 long long dr=r1-r0,dz=z1-z0,len,hw,pr,pz,ur,uz,vr[6],vz[6],cr[12],cz[12];
 POINT pt[12];int i,j,m=0,st_key=(gm_map_style==3?1:gm_map_style)|(gm_map_shader<<3);
 H br,pn,ob,op;
 if(qstyle!=st_key){
  U32 sky=gm_theme(GM_T_SKY),asph=gm_theme(GM_T_ROAD),edge=gm_theme(GM_T_ROAD_EDGE);
  U32 night_hi=gm_map_style==2?GM_MAP_RGB(88,118,142):GM_MAP_RGB(154,174,194);
  if(qstyle>=0){
   for(i=0;i<2;i++)for(j=0;j<9;j++){if(qbr[i][j])DeleteObject(qbr[i][j]);if(qpn[i][j])DeleteObject(qpn[i][j]);}
   for(i=0;i<16;i++){if(shd_br[i])DeleteObject(shd_br[i]);if(shd_pn[i])DeleteObject(shd_pn[i]);}
  }
  for(i=0;i<2;i++)for(j=0;j<9;j++){
   U32 col=i?gm_map_edge[j]:gm_map_fill[j];
   if(gm_map_style)col=j==8?gm_theme(i?GM_T_BORDER:GM_T_PARKING):gm_theme(i?GM_T_ROAD_EDGE:GM_T_ROAD);
   if(gm_map_shader&&i&&j<8)col=gm_theme_mix(edge,GM_MAP_RGB(26,34,42),30);
   qbr[i][j]=CreateSolidBrush(col);qpn[i][j]=CreatePen(0,1,col);
  }
  for(i=0;i<16;i++){
   U32 dark=gm_theme_mix(asph,GM_MAP_RGB(34,42,50),22);
   U32 sheen=gm_theme_mix(night_hi,sky,38);
   U32 col=i<10?gm_theme_mix(dark,asph,i*100/9):gm_theme_mix(asph,sheen,(i-9)*100/7);
   shd_rgb[i]=col;shd_br[i]=CreateSolidBrush(col);shd_pn[i]=CreatePen(0,1,col);
  }
  qstyle=st_key;
 }
 {unsigned long long l2=(unsigned long long)(dr*dr+dz*dz);if(l2<4)return;len=(long long)gm_car_isqrt(l2);if(len<1)return;}
 hw=gm_map_road_dm[cls]/2+(casing?(hyb_blend?4:gm_map_style?6:8):0);
 pr=dz*hw/len;pz=-dr*hw/len;
 ur=dr*(hw*4/10)/len;uz=dz*(hw*4/10)/len;
 vr[0]=r0-pr;vz[0]=z0-pz; vr[1]=r0-ur;vz[1]=z0-uz; vr[2]=r0+pr;vz[2]=z0+pz;
 vr[3]=r1+pr;vz[3]=z1+pz; vr[4]=r1+ur;vz[4]=z1+uz; vr[5]=r1-pr;vz[5]=z1-pz;
 for(i=0;i<6;i++){j=(i+1)%6;
  if(vz[i]>=90){cr[m]=vr[i];cz[m++]=vz[i];}
  if((vz[i]>=90)!=(vz[j]>=90)){cr[m]=vr[i]+(vr[j]-vr[i])*(90-vz[i])/(vz[j]-vz[i]);cz[m++]=90;}
 }
 if(m<3)return;
 for(i=0;i<m;i++){pt[i].x=gm_map_proj_x(k,cr[i],cz[i]);pt[i].y=gm_map_proj_y(k,cz[i]);}
 if(!gm_map_onscreen(pt,m))return;
 if(hyb_blend){
  U32 col=casing?GM_MAP_RGB(48,56,64):GM_MAP_RGB(72,80,88);
  if(!casing){long long zmid=(z0+z1)/2;int fres=(int)((zmid-350)*10/2200);if(fres<0)fres=0;if(fres>10)fres=10;
   int idx=2+fres;if(idx>15)idx=15;col=shd_rgb[idx];}
  gm_aerial_blend_road(dc,pt,m,col,casing);
  return;
 }
 if(gm_map_shader&&!casing&&cls<8){
  long long zmid=(z0+z1)/2;int fres=(int)((zmid-350)*10/2200);if(fres<0)fres=0;if(fres>10)fres=10;
  int glint=(int)((dr<0?-dr:dr)*4/len);
  int idx=3+fres+glint;if(idx<0)idx=0;if(idx>15)idx=15;
  br=shd_br[idx];pn=shd_pn[idx];
 }else{br=qbr[casing][cls];pn=qpn[casing][cls];}
 if(br&&pn){ob=SelectObject(dc,br);op=SelectObject(dc,pn);Polygon(dc,pt,m);SelectObject(dc,op);SelectObject(dc,ob);}
}
static void gm_map_road_quad3d(H dc,const GM_MAP_CAM*k,long long r0,long long z0,long long r1,long long z1,int cls,int casing){gm_map_road_quad3d_ex(dc,k,r0,z0,r1,z1,cls,casing,0);}
static void gm_map_piece3d(H dc,const GM_MAP_CAM*k,long long r0,long long z0,long long r1,long long z1,int cls,int casing,H pens[2][GM_MAP_CLASSES][GM_MAP_PENS]);
static void gm_map_segment3d(H dc,const GM_MAP_CAM*k,int la0,int lo0,int la1,int lo1,int cls,int casing,H pens[2][GM_MAP_CLASSES][GM_MAP_PENS]){
 long long r0,z0,r1,z1,zmin;
 gm_map_to_cam(k,la0,lo0,&r0,&z0);gm_map_to_cam(k,la1,lo1,&r1,&z1);
 if(z0<GM_MAP_NEAR&&z1<GM_MAP_NEAR)return;
 if(z0>40000&&z1>40000)return;
 zmin=z0<z1?z0:z1;
 /* Use true 3D perspective capsule quads for near/mid roads (cls 0..8): zero pinching! */
 if(cls<9&&zmin<=2800){
  if(z0<GM_MAP_NEAR){r0=r1+(r0-r1)*(z1-GM_MAP_NEAR)/(z1-z0);z0=GM_MAP_NEAR;}
  if(z1<GM_MAP_NEAR){r1=r0+(r1-r0)*(z0-GM_MAP_NEAR)/(z0-z1);z1=GM_MAP_NEAR;}
  gm_map_road_quad3d(dc,k,r0,z0,r1,z1,cls,casing);
  return;
 }
 if(z0<GM_MAP_NEAR){r0=r1+(r0-r1)*(z1-GM_MAP_NEAR)/(z1-z0);z0=GM_MAP_NEAR;}
 if(z1<GM_MAP_NEAR){r1=r0+(r1-r0)*(z0-GM_MAP_NEAR)/(z0-z1);z1=GM_MAP_NEAR;}
 gm_map_piece3d(dc,k,r0,z0,r1,z1,cls,casing,pens);}
/* one clipped piece; long pieces are split so the width follows the depth */
static void gm_map_piece3d(H dc,const GM_MAP_CAM*k,long long r0,long long z0,long long r1,long long z1,int cls,int casing,H pens[2][GM_MAP_CLASSES][GM_MAP_PENS]){
 int w,b;POINT pt[2];long long dz=z1>z0?z1-z0:z0-z1,zmin=z1<z0?z1:z0;
 if(dz>200&&dz*3>zmin){long long rm=(r0+r1)/2,zm=(z0+z1)/2;gm_map_piece3d(dc,k,r0,z0,rm,zm,cls,casing,pens);gm_map_piece3d(dc,k,rm,zm,r1,z1,cls,casing,pens);return;}
 if(cls>=6&&cls<=8&&zmin>6000)return;
 pt[0].x=gm_map_proj_x(k,r0,z0);pt[0].y=gm_map_proj_y(k,z0);pt[1].x=gm_map_proj_x(k,r1,z1);pt[1].y=gm_map_proj_y(k,z1);
#ifdef GM_MAP_DEBUG
 if(!casing&&r0>-60&&r0<60&&z0<2000)printf("dbg cls=%d r=%lld z=%lld..%lld w=%d\n",cls,r0,z0,z1,(int)((long long)gm_map_road_dm[cls]*GM_MAP_F/((z0+z1)/2)));
#endif
 if((pt[0].x<0&&pt[1].x<0)||(pt[0].x>GM_MAP_W&&pt[1].x>GM_MAP_W)||(pt[0].y>GM_MAP_H+40&&pt[1].y>GM_MAP_H+40))return;
 w=(int)((long long)gm_map_road_dm[cls]*GM_MAP_F/((z0+z1)/2));if(w<1)w=1;if(cls==12){if(w<2)w=2;if(w>7)w=7;}b=w>=GM_MAP_PENS-3?GM_MAP_PENS-3:w;
 if(gm_map_style){int cap=cls==12?6:cls==8?24:cls==7?30:cls>=6?34:cls>=4?40:44;if(b>cap)b=cap;}
 if(casing)b+=gm_map_style?1:2;
 if(!pens[casing][cls][b]){U32 col=casing?gm_map_edge[cls]:gm_map_fill[cls];
  if(gm_map_style)col=cls==12?(casing?gm_theme(GM_T_PANEL):gm_theme(GM_T_ROUTE)):cls==8?gm_theme(casing?GM_T_BORDER:GM_T_PARKING):cls<8?gm_theme(casing?GM_T_ROAD_EDGE:GM_T_ROAD):col;
  if(w<=2&&cls<12){int ch;U32 fade=0,land=gm_theme(GM_T_GROUND);for(ch=0;ch<24;ch+=8)fade|=((((col>>ch)&255)+3*((land>>ch)&255))/4)<<ch;col=fade;}
  pens[casing][cls][b]=CreatePen(0,b,col);}
 if(pens[casing][cls][b]){SelectObject(dc,pens[casing][cls][b]);Polyline(dc,pt,2);}}
static void gm_map_car(H dc,int cx,int gy,int width){int i,k;POINT p[12];int s1000=width*1000/200;
 for(i=0;i<GM_CAR_SHAPES;i++){const GM_CAR_SHAPE*c=&gm_car_shapes[i];H br,pn,ob,op;int ow=c->outline*s1000/2000;
  for(k=0;k<c->n;k++){p[k].x=cx+c->xy[2*k]*s1000/1000;p[k].y=gy+c->xy[2*k+1]*s1000/1000;}
  br=CreateSolidBrush(GM_MAP_RGB(c->r,c->g,c->b));pn=c->outline?CreatePen(0,ow<1?1:ow,GM_MAP_RGB(41,36,34)):CreatePen(0,1,GM_MAP_RGB(c->r,c->g,c->b));
  if(br&&pn){ob=SelectObject(dc,br);op=SelectObject(dc,pn);Polygon(dc,p,c->n);SelectObject(dc,op);SelectObject(dc,ob);}if(br)DeleteObject(br);if(pn)DeleteObject(pn);}}

/* 2.0.22: low-poly 3D Azera (2011 HG), K.K. flat colours with ink outlines. Model in real
 * decimetres (x right, y forward, z up; 4.9 x 1.86 x 1.47 m), drawn GM_MAP_CAR_SCALE % size. */
#define GM_MAP_CAR_SCALE 350
typedef struct{signed char n;unsigned char col;short v[6][3];unsigned char part;}GM_CAR_FACE;   /* v in dm x10 */
enum{CP_SHADOW,CP_TIRE,CP_DARK,CP_MID,CP_LIGHT,CP_GLASS,CP_TAIL,CP_CHROME,CP_PLATE,CP_ALLOY,CP_LAMP,CP_BODY0,CP_BODY1,CP_BODY2,CP_BODY3,CP_BODY4,CP_BODY5,CP_BODY6,CP_BODY7};
static const U32 gm_car_pal[]={GM_MAP_RGB(178,187,177),GM_MAP_RGB(31,34,38),GM_MAP_RGB(34,42,48),GM_MAP_RGB(51,64,71),GM_MAP_RGB(79,96,103),GM_MAP_RGB(38,65,78),GM_MAP_RGB(210,55,57),GM_MAP_RGB(211,225,225),GM_MAP_RGB(243,244,228),GM_MAP_RGB(113,136,144),GM_MAP_RGB(234,246,240),GM_MAP_RGB(33,43,48),GM_MAP_RGB(38,48,54),GM_MAP_RGB(43,54,60),GM_MAP_RGB(48,60,66),GM_MAP_RGB(54,67,73),GM_MAP_RGB(61,75,81),GM_MAP_RGB(68,83,89),GM_MAP_RGB(76,92,99)};
#include "nav-car-mesh.h"
#include "nav-car-motion.c"
#define GM_CAR_FACES ((int)(sizeof gm_car_faces/sizeof gm_car_faces[0]))
static RECT gm_map_car_bounds;
/* Sleek real-time directional + clearcoat specular + Fresnel shader for the 3D Azera,
 * with a 2-layer grounded contact shadow and cached theme-blended GDI brush ramps.
 * On WinCE, caches the 806-face Azera into a 240x180 masked offscreen sprite
 * (SRCAND + SRCPAINT BitBlt = <0.3 ms/frame vs ~80 ms/frame rasterizing 806 polygons). */
static void gm_map_car3d_raster(H dc,H mask_dc,int offx,int offy,const GM_MAP_CAM*k,long long cr,long long cf,int rel){
 int order[GM_CAR_FACES],depth[GM_CAR_FACES],i,j,s=gm_map_sin(rel),c=gm_map_cosd(rel),sc=gm_theme_car_scale();
 POINT p[6],sh[8];
 static int shade_style=-1;
 static H body_br[16],body_pn[16],glass_br[8],glass_pn[8],chrome_br[4],chrome_pn[4];
 static H br_sh0,pn_sh0,br_sh1,pn_sh1,br_tire,pn_tire,br_alloy,pn_alloy,br_tail,pn_tail,br_lamp,pn_lamp,br_plate,pn_ink,br_blk,pn_blk;
 int st_key=(gm_map_style==3&&gm_aerial_visible)?3:(gm_map_style==3?1:gm_map_style);
 if(shade_style!=st_key){
  U32 sky=gm_theme(GM_T_SKY),road=gm_theme(GM_T_ROAD),spec=st_key==2?GM_MAP_RGB(152,202,236):GM_MAP_RGB(218,232,244);
  U32 base_dark=st_key==2?GM_MAP_RGB(20,28,36):st_key==3?GM_MAP_RGB(26,32,40):GM_MAP_RGB(24,31,38);
  U32 base_mid=gm_theme_mix(st_key==2?GM_MAP_RGB(44,58,72):GM_MAP_RGB(56,66,76),sky,14);
  U32 base_hi=gm_theme_mix(st_key==2?GM_MAP_RGB(78,104,126):GM_MAP_RGB(96,112,126),sky,22);
  U32 sh_outer=st_key==3?GM_MAP_RGB(56,60,62):gm_theme_mix(road,GM_MAP_RGB(26,34,40),36);
  U32 sh_inner=st_key==3?GM_MAP_RGB(24,28,32):gm_theme_mix(road,GM_MAP_RGB(16,22,28),72);
  if(shade_style>=0){
   for(i=0;i<16;i++){if(body_br[i])DeleteObject(body_br[i]);if(body_pn[i])DeleteObject(body_pn[i]);}
   for(i=0;i<8;i++){if(glass_br[i])DeleteObject(glass_br[i]);if(glass_pn[i])DeleteObject(glass_pn[i]);}
   for(i=0;i<4;i++){if(chrome_br[i])DeleteObject(chrome_br[i]);if(chrome_pn[i])DeleteObject(chrome_pn[i]);}
   if(br_sh0)DeleteObject(br_sh0);if(pn_sh0)DeleteObject(pn_sh0);if(br_sh1)DeleteObject(br_sh1);if(pn_sh1)DeleteObject(pn_sh1);
   if(br_tire)DeleteObject(br_tire);if(pn_tire)DeleteObject(pn_tire);if(br_alloy)DeleteObject(br_alloy);if(pn_alloy)DeleteObject(pn_alloy);
   if(br_tail)DeleteObject(br_tail);if(pn_tail)DeleteObject(pn_tail);if(br_lamp)DeleteObject(br_lamp);if(pn_lamp)DeleteObject(pn_lamp);
   if(br_plate)DeleteObject(br_plate);if(pn_ink)DeleteObject(pn_ink);if(br_blk)DeleteObject(br_blk);if(pn_blk)DeleteObject(pn_blk);
  }
  for(i=0;i<16;i++){U32 col;
   if(i<6)col=gm_theme_mix(base_dark,base_mid,i*100/6);
   else if(i<12)col=gm_theme_mix(base_mid,base_hi,(i-6)*100/6);
   else col=gm_theme_mix(base_hi,spec,(i-11)*100/5);
   body_br[i]=CreateSolidBrush(col);body_pn[i]=CreatePen(0,1,col);}
  for(i=0;i<8;i++){U32 g0=st_key==2?GM_MAP_RGB(14,26,38):GM_MAP_RGB(18,34,48);
   U32 g1=gm_theme_mix(st_key==2?GM_MAP_RGB(56,92,118):GM_MAP_RGB(76,112,134),sky,25);
   U32 col=i<6?gm_theme_mix(g0,g1,i*100/5):gm_theme_mix(g1,spec,(i-5)*100/3);
   glass_br[i]=CreateSolidBrush(col);glass_pn[i]=CreatePen(0,1,col);}
  for(i=0;i<4;i++){U32 col=gm_theme_mix(GM_MAP_RGB(128,142,152),GM_MAP_RGB(244,249,252),i*100/3);
   chrome_br[i]=CreateSolidBrush(col);chrome_pn[i]=CreatePen(0,1,col);}
  br_sh0=CreateSolidBrush(sh_outer);pn_sh0=CreatePen(0,1,sh_outer);
  br_sh1=CreateSolidBrush(sh_inner);pn_sh1=CreatePen(0,1,sh_inner);
  br_tire=CreateSolidBrush(GM_MAP_RGB(22,26,30));pn_tire=CreatePen(0,1,GM_MAP_RGB(22,26,30));
  br_alloy=CreateSolidBrush(GM_MAP_RGB(168,184,194));pn_alloy=CreatePen(0,1,GM_MAP_RGB(126,142,152));
  {U32 tc=st_key==2||st_key==3?GM_MAP_RGB(250,44,52):GM_MAP_RGB(226,40,46);br_tail=CreateSolidBrush(tc);pn_tail=CreatePen(0,1,tc);}
  br_lamp=CreateSolidBrush(GM_MAP_RGB(244,250,255));pn_lamp=CreatePen(0,1,GM_MAP_RGB(244,250,255));
  br_plate=CreateSolidBrush(GM_MAP_RGB(238,242,240));pn_ink=CreatePen(0,1,GM_MAP_RGB(48,58,66));
  br_blk=CreateSolidBrush(0);pn_blk=CreatePen(0,1,0);
  shade_style=st_key;
 }
 /* Soft 2-layer ground drop shadow (tight hugging AO halo + dark under-chassis core) */
 {static const short ox[8]={-106,-80,80,106,106,80,-80,-106},oy[8]={-252,-268,-268,-252,250,266,266,250};
  static const short ix[8]={-92,-68,68,92,92,68,-68,-92},iy[8]={-238,-250,-250,-238,236,248,248,236};
  int pass;
  for(pass=0;pass<2;pass++){const short*sx=pass?ix:ox,*sy=pass?iy:oy;int ok=1;
   for(j=0;j<8;j++){long long x=sx[j],y=sy[j],r,fw,zd;
    r=cr*10+((x*c+y*s)>>14)*sc/100;fw=cf*10+((-x*s+y*c)>>14)*sc/100;zd=fw+(long long)k->dist*10;
    if(zd<GM_MAP_NEAR*10){ok=0;break;}
    sh[j].x=GM_MAP_W/2+(int)((long long)GM_MAP_F*r/zd)-offx;sh[j].y=GM_MAP_HORIZON+(int)((long long)GM_MAP_F*((long long)k->height*10-2)/zd)-offy;}
   if(ok&&br_sh0&&br_sh1){H ob=SelectObject(dc,pass?br_sh1:br_sh0),op=SelectObject(dc,pass?pn_sh1:pn_sh0);Polygon(dc,sh,8);SelectObject(dc,op);SelectObject(dc,ob);
    if(mask_dc&&br_blk&&pn_blk&&!pass){H mb=SelectObject(mask_dc,br_blk),mp=SelectObject(mask_dc,pn_blk);Polygon(mask_dc,sh,8);SelectObject(mask_dc,mp);SelectObject(mask_dc,mb);}}}
 }
 gm_map_car_bounds.left=gm_map_car_bounds.top=4000;gm_map_car_bounds.right=gm_map_car_bounds.bottom=-4000;
 for(i=0;i<GM_CAR_FACES;i++){const GM_CAR_FACE*f=&gm_car_faces[i];long long sum=0;for(j=0;j<f->n;j++){long long x,y,z;gm_car_vertex(f,j,&x,&y,&z);sum+=cf*10+((-x*s+y*c)>>14)*sc/100;}
  depth[i]=f->col==CP_SHADOW?2000000000:(int)(sum/f->n);order[i]=i;}
 for(i=1;i<GM_CAR_FACES;i++){int o=order[i],d=depth[o];for(j=i-1;j>=0&&depth[order[j]]<d;j--)order[j+1]=order[j];order[j+1]=o;}   /* far first */
 /* Angled studio key light L=(-135, 115, 185) and tight clearcoat halfway H=(-95, -135, 194) (len ~256). */
 {long long cx0=cr*10,cy0=cf*10,cz0=(long long)55*sc/100;
  for(i=0;i<GM_CAR_FACES;i++){const GM_CAR_FACE*f=&gm_car_faces[order[i]];H br=0,pn=0,ob,op;int ok=1;
   long long vx[6],vy[6],vz[6];
   if(f->col==CP_SHADOW)continue;
   for(j=0;j<f->n;j++){long long x,y,z,r,fw,zd,h;gm_car_vertex(f,j,&x,&y,&z);
    r=cr*10+((x*c+y*s)>>14)*sc/100;fw=cf*10+((-x*s+y*c)>>14)*sc/100;h=z*sc/100;
    vx[j]=r;vy[j]=fw;vz[j]=h;
    zd=fw+(long long)k->dist*10;if(zd<GM_MAP_NEAR*10){ok=0;break;}
    p[j].x=GM_MAP_W/2+(int)((long long)GM_MAP_F*r/zd)-offx;p[j].y=GM_MAP_HORIZON+(int)((long long)GM_MAP_F*((long long)k->height*10-h)/zd)-offy;}
   if(!ok)continue;
   for(j=0;j<f->n;j++){int sx=p[j].x+offx,sy=p[j].y+offy;if(sx<gm_map_car_bounds.left)gm_map_car_bounds.left=sx;if(sx>gm_map_car_bounds.right)gm_map_car_bounds.right=sx;if(sy<gm_map_car_bounds.top)gm_map_car_bounds.top=sy;if(sy>gm_map_car_bounds.bottom)gm_map_car_bounds.bottom=sy;}
   if(f->col==CP_TIRE){br=br_tire;pn=pn_tire;}
   else if(f->col==CP_ALLOY){br=br_alloy;pn=pn_alloy;}
   else if(f->col==CP_TAIL){br=br_tail;pn=pn_tail;}
   else if(f->col==CP_LAMP){br=br_lamp;pn=pn_lamp;}
   else if(f->col==CP_PLATE){br=br_plate;pn=pn_ink;}
   else{
    long long ux=vx[1]-vx[0],uy=vy[1]-vy[0],uz=vz[1]-vz[0],wx=vx[2]-vx[0],wy=vy[2]-vy[0],wz=vz[2]-vz[0];
    long long nx=uy*wz-uz*wy,ny=uz*wx-ux*wz,nz=ux*wy-uy*wx;
    long long mx=(vx[0]+vx[2])/2-cx0,my=(vy[0]+vy[2])/2-cy0,mz=(vz[0]+vz[2])/2-cz0;
    unsigned long long len2=(unsigned long long)(nx*nx+ny*ny+nz*nz);
    int nnx=0,nny=0,nnz=256,ndotl,ndoth,ndotv,specv,rim,lit;
    if(nx*mx+ny*my+nz*mz<0){nx=-nx;ny=-ny;nz=-nz;}
#ifndef GM_MAP_HOST
    /* Skip faces turned away from the chase camera (~45% fewer GDI Polygons on WinCE). */
    if(nx*(vx[0]+vx[2])/2+ny*((vy[0]+vy[2])/2+(long long)k->dist*10)+nz*((vz[0]+vz[2])/2-(long long)k->height*10)>0)continue;
#endif
    if(len2>0){U32 len=gm_car_isqrt(len2);if(len){nnx=(int)(nx*256/(long long)len);nny=(int)(ny*256/(long long)len);nnz=(int)(nz*256/(long long)len);}}
    ndotl=(nnx*-135+nny*115+nnz*185)>>8;if(ndotl<0)ndotl=0;
    ndoth=(nnx*-95+nny*-135+nnz*194)>>8;if(ndoth<0)ndoth=0;
    ndotv=(nny*-230+nnz*110)>>8;if(ndotv<0)ndotv=0;if(ndotv>256)ndotv=256;
    /* Tight clearcoat specular (ndoth^8) + subtle Fresnel rim */
    {int h2=(ndoth*ndoth)>>8,h4=(h2*h2)>>8;specv=(h4*h4)>>8;rim=((256-ndotv)*(256-ndotv))>>10;}
    if(f->col==CP_GLASS){
     lit=(nnz>0?nnz/4:0)+ndotl/3+(specv*3)/2+rim/3;
     {int idx=lit*8/300;if(idx<0)idx=0;if(idx>7)idx=7;br=glass_br[idx];pn=glass_pn[idx];}
    }else if(f->col==CP_CHROME){
     lit=70+ndotl/2+specv+rim/2;
     {int idx=lit*4/320;if(idx<0)idx=0;if(idx>3)idx=3;br=chrome_br[idx];pn=chrome_pn[idx];}
    }else{
     /* Sleek satin metallic graphite/obsidian with crisp localized clearcoat glint */
     lit=(nnz+256)/6+(ndotl*5)/8+(specv*9)/5+(rim*2)/5;
     {int idx=lit*16/360;if(idx<0)idx=0;if(idx>15)idx=15;br=body_br[idx];pn=body_pn[idx];}
    }
   }
   if(!br)continue;
   ob=SelectObject(dc,br);op=SelectObject(dc,pn?pn:br_tire);Polygon(dc,p,f->n);SelectObject(dc,op);SelectObject(dc,ob);
   if(mask_dc&&br_blk&&pn_blk){H mb=SelectObject(mask_dc,br_blk),mp=SelectObject(mask_dc,pn_blk);Polygon(mask_dc,p,f->n);SelectObject(mask_dc,mp);SelectObject(mask_dc,mb);}
  }
 }
}
static void gm_map_car3d(H dc,const GM_MAP_CAM*k,long long cr,long long cf,int rel){
#ifdef GM_MAP_HOST
 gm_map_car3d_raster(dc,0,0,0,k,cr,cf,rel);
#else
 #define GM_CAR_SW 240
 #define GM_CAR_SH 180
 static CACHE spr,msk;static int spr_key=-1;static RECT spr_bounds;
 int st_key=(gm_map_style==3&&gm_aerial_visible)?3:(gm_map_style==3?1:gm_map_style);
 int rel_q=((rel%360+540)%360-180)/2,lean_q=gm_car_lean,steer_q=gm_car_steer/5;
 int base_y=gm_map_proj_y(k,k->dist),ox=GM_MAP_W/2-GM_CAR_SW/2,oy=base_y-112;
 int key=((st_key&7)<<24)|((gm_map_cam&7)<<20)|(((rel_q+180)&511)<<10)|(((lean_q+32)&63)<<4)|((steer_q+8)&15);
 if(cr<-18||cr>18||cf<-18||cf>18){gm_map_car3d_raster(dc,0,0,0,k,cr,cf,rel);return;}
 if((!spr.dc&&!cache_create(&spr,dc,GM_CAR_SW,GM_CAR_SH))||(!msk.dc&&!cache_create(&msk,dc,GM_CAR_SW,GM_CAR_SH))){
  gm_map_car3d_raster(dc,0,0,0,k,cr,cf,rel);return;}
 if(spr_key!=key){RECT r={0,0,GM_CAR_SW,GM_CAR_SH};H wbr=CreateSolidBrush(rgb(255,255,255)),bbr=CreateSolidBrush(0);
  if(wbr){FillRect(msk.dc,&r,wbr);DeleteObject(wbr);}
  if(bbr){FillRect(spr.dc,&r,bbr);DeleteObject(bbr);}
  gm_map_car3d_raster(spr.dc,msk.dc,ox,oy,k,0,0,rel_q*2);
  spr_bounds=gm_map_car_bounds;spr_key=key;}
 {int dx=cr?(gm_map_proj_x(k,cr,k->dist)-GM_MAP_W/2):0;
  int dy=(cf?(gm_map_proj_y(k,k->dist+cf)-base_y):0)-gm_car_bounce/4;
  BitBlt(dc,ox+dx,oy+dy,GM_CAR_SW,GM_CAR_SH,msk.dc,0,0,0x008800c6);   /* SRCAND */
  BitBlt(dc,ox+dx,oy+dy,GM_CAR_SW,GM_CAR_SH,spr.dc,0,0,0x00ee0086);   /* SRCPAINT */
  gm_map_car_bounds.left=spr_bounds.left+dx;gm_map_car_bounds.right=spr_bounds.right+dx;
  gm_map_car_bounds.top=spr_bounds.top+dy;gm_map_car_bounds.bottom=spr_bounds.bottom+dy;}
 #undef GM_CAR_SW
 #undef GM_CAR_SH
#endif
}
#include "nav-road-text.c"
#include "nav-labels3d.c"
#include "nav-scenery.c"
static void gm_map_render3d(H dc){GM_MAP_CAM k;static H pens[2][GM_MAP_CLASSES][GM_MAP_PENS],sky_br[32],gnd_br[48];static int pens_style=-1,bg_style=-1;static POINT pts[GM_MAP_PTS];
 typedef struct{int la0,lo0,la1,lo1,r0,z0,r1,z1;unsigned char cls;}GM_3D_SEG;
 static GM_3D_SEG segs[1536];
 int ty,tx,cty,ctx,pass,i,y,aero_full,bg_key;U32 t0=GetTickCount(),tiles=0;RECT r;
 if(!gm_map_cache.dc&&!cache_create(&gm_map_cache,dc,GM_MAP_W,GM_MAP_H))return;dc=gm_map_cache.dc;
 /* Cached sky & ground band brushes: zero per-frame GDI CreateSolidBrush/DeleteObject churn on ARM7TDMI! */
 bg_key=(gm_map_style==3?1:gm_map_style)|(gm_map_shader<<3);
 if(bg_style!=bg_key){
  U32 top=gm_map_shader?(gm_map_style==2?rgb(14,26,42):rgb(138,186,226)):gm_theme(GM_T_SKY);
  U32 low=gm_map_shader?(gm_map_style==2?rgb(48,72,90):rgb(234,242,246)):gm_theme(GM_T_SKY_LOW);
  U32 haze=gm_map_style==2?rgb(48,72,90):rgb(232,240,244);
  U32 nearg=gm_map_style==2?rgb(34,48,54):rgb(220,228,210);
  if(bg_style>=0){for(i=0;i<32;i++)if(sky_br[i]){DeleteObject(sky_br[i]);sky_br[i]=0;}for(i=0;i<48;i++)if(gnd_br[i]){DeleteObject(gnd_br[i]);gnd_br[i]=0;}}
  for(i=0;i<31;i++){U32 sky=gm_theme_mix(top,low,(i*2)*100/(GM_MAP_HORIZON+1));sky_br[i]=CreateSolidBrush(sky);}
  for(i=0;i<46;i++){
   int yy=GM_MAP_HORIZON+i*8,t=(yy-GM_MAP_HORIZON)*100/(GM_MAP_H-GM_MAP_HORIZON);
   int w=t<35?100-t*2:30-(t-35)*30/65;if(w<0)w=0;if(w>100)w=100;
   gnd_br[i]=CreateSolidBrush(gm_map_shader?gm_theme_mix(nearg,haze,w):gm_theme(GM_T_GROUND));
  }
  bg_style=bg_key;
 }
 for(i=0;i<31;i++){y=i*2;r.left=0;r.right=GM_MAP_W;r.top=y;r.bottom=y+2>GM_MAP_HORIZON+1?GM_MAP_HORIZON+1:y+2;if(sky_br[i])FillRect(dc,&r,sky_br[i]);}
 {int d=gm_map_clat<0?-gm_map_clat/1000000:gm_map_clat/1000000;k.cosq=gm_map_cos[d>89?89:d];}
 k.lat=gm_map_clat;k.lon=gm_map_clon;k.s=gm_map_sin(gm_map_heading);k.c=gm_map_cosd(gm_map_heading);
 k.dist=gm_theme_camera_distance(gm_map_cam_pct[gm_map_cam]);k.height=gm_theme_camera_height(gm_map_cam_pct[gm_map_cam]);
 if(gm_map_nlevels<3)return;
 cty=(int)(((long long)k.lat-gm_map_minlat)/(long long)gm_map_lv[2].size);ctx=(int)(((long long)k.lon-gm_map_minlon)/(long long)gm_map_lv[2].size);
 aero_full=gm_aerial_covers3d(&k);
 if(aero_full&&!gm_aerial_fill3d(dc,&k,1))aero_full=0;
 if(!aero_full){
  if(gm_map_shader){
   for(i=0;i<46;i++){y=GM_MAP_HORIZON+i*8;if(y>=GM_MAP_H)break;r.left=0;r.right=GM_MAP_W;r.top=y;r.bottom=y+8>GM_MAP_H?GM_MAP_H:y+8;if(gnd_br[i])FillRect(dc,&r,gnd_br[i]);}
  }else{
   r.left=0;r.right=GM_MAP_W;r.top=GM_MAP_HORIZON;r.bottom=GM_MAP_H;if(gnd_br[0])FillRect(dc,&r,gnd_br[0]);
  }
  if(pens_style!=bg_key){int a,b2,c2;for(a=0;a<2;a++)for(b2=0;b2<GM_MAP_CLASSES;b2++)for(c2=0;c2<GM_MAP_PENS;c2++)if(pens[a][b2][c2]){DeleteObject(pens[a][b2][c2]);pens[a][b2][c2]=0;}pens_style=bg_key;}
  /* Single-pass 3x3 tile decode (9 tiles fit completely inside the 18-slot LRU cache ->
   * zero USB thrashing vs 5x5=25 tiles!) with cached area brushes and shared segs[]. */
  {static H area_br[10],area_pn[10];static int area_style=-1;
   int nsegs=0;
   if(area_style!=bg_key){int k2;
    if(area_style>=0)for(k2=0;k2<10;k2++){if(area_br[k2]){DeleteObject(area_br[k2]);area_br[k2]=0;}if(area_pn[k2]){DeleteObject(area_pn[k2]);area_pn[k2]=0;}}
    for(k2=1;k2<10;k2++){U32 col=gm_map_area_color(k2);if(gm_map_shader&&k2==1)col=gm_theme_mix(col,gm_theme(GM_T_SKY),28);
     area_br[k2]=CreateSolidBrush(col);area_pn[k2]=CreatePen(0,1,col);}
    area_style=bg_key;}
   gm_surface_begin();
   for(ty=cty-1;ty<=cty+1;ty++)for(tx=ctx-1;tx<=ctx+1;tx++){
    GM_MAP_SLOT*s;const unsigned char*b;U32 p=2,end,nl;long long ox,oy;U32 size=gm_map_lv[2].size;
    if(!gm_map_tile_in_frustum(&k,ty,tx,size,16000))continue;
    s=gm_map_tile(2,ty,tx);
    if(!s)continue;b=s->raw;end=s->len;nl=b[0]|b[1]<<8;tiles++;
    ox=(long long)gm_map_minlon+(long long)tx*size;oy=(long long)gm_map_minlat+(long long)ty*size;
    for(i=0;i<(int)nl&&p+4<=end;i++){int c=b[p],x=0,yy=0,pla=0,plo=0;U32 n,j;p+=4;n=gm_map_varint(b,&p,end);
     if(c>=GM_MAP_CLASSES){for(j=0;j<n*2&&p<end;j++)gm_map_varint(b,&p,end);continue;}
     for(j=0;j<n&&p<end;j++){int la,lo;x+=gm_map_unzz(gm_map_varint(b,&p,end));yy+=gm_map_unzz(gm_map_varint(b,&p,end));
      la=(int)(oy+(((long long)yy*size)>>12));lo=(int)(ox+(((long long)x*size)>>12));
      if(j&&nsegs<1536){long long r0,z0,r1,z1;gm_map_to_cam(&k,pla,plo,&r0,&z0);gm_map_to_cam(&k,la,lo,&r1,&z1);
       if(!(z0<GM_MAP_NEAR&&z1<GM_MAP_NEAR)&&!(z0>16000&&z1>16000)){
        if(z0<GM_MAP_NEAR){r0=r1+(r0-r1)*(z1-GM_MAP_NEAR)/(z1-z0);z0=GM_MAP_NEAR;}
        if(z1<GM_MAP_NEAR){r1=r0+(r1-r0)*(z0-GM_MAP_NEAR)/(z0-z1);z1=GM_MAP_NEAR;}
        if(!((r0*3<-(z0*2+360)&&r1*3<-(z1*2+360))||(r0*3>(z0*2+360)&&r1*3>(z1*2+360)))){
         GM_3D_SEG*g=&segs[nsegs++];g->la0=pla;g->lo0=plo;g->la1=la;g->lo1=lo;g->cls=(unsigned char)c;
         g->r0=(int)r0;g->z0=(int)z0;g->r1=(int)r1;g->z1=(int)z1;}}}
      pla=la;plo=lo;}}
    if(p+2<=end){U32 na=b[p]|b[p+1]<<8,a;p+=2;
     for(a=0;a<na&&p<end;a++){int kind=b[p++],x=0,yy=0,ok=kind!=8,m=0;U32 n=gm_map_varint(b,&p,end),j;
      if(kind==8){for(j=0;j<n*2&&p<end;j++)gm_map_varint(b,&p,end);continue;}
      for(j=0;j<n&&p<end;j++){long long rr,zz;x+=gm_map_unzz(gm_map_varint(b,&p,end));yy+=gm_map_unzz(gm_map_varint(b,&p,end));
       {int la=(int)(oy+(((long long)yy*size)>>12)),lo=(int)(ox+(((long long)x*size)>>12));
        if(kind==9&&j<256){gm_surface_ring[j].x=lo;gm_surface_ring[j].y=la;}
        gm_map_to_cam(&k,la,lo,&rr,&zz);if(zz<GM_MAP_NEAR){ok=0;continue;}
        if(m<GM_MAP_PTS){pts[m].x=gm_map_proj_x(&k,rr,zz);pts[m].y=gm_map_proj_y(&k,zz);m++;}}}
      if(kind==9&&n<=256)gm_surface_parking3d(dc,&k,gm_surface_ring,(int)n);
      else if(ok&&m>=3&&kind>0&&kind<10&&area_br[kind]&&area_pn[kind]&&gm_map_onscreen(pts,m)){
       H o1=SelectObject(dc,area_br[kind]),o2=SelectObject(dc,area_pn[kind]);Polygon(dc,pts,m);SelectObject(dc,o2);SelectObject(dc,o1);}}}}
   /* Draw road casings, service/rail/water fills, hardball fills, and lane paint from segs[] */
   for(pass=1;pass<5;pass++)for(i=0;i<nsegs;i++){GM_3D_SEG*g=&segs[i];int c=g->cls;int zmin=g->z0<g->z1?g->z0:g->z1;
    if((pass==1&&c>8)||(pass==2&&c<8)||(pass==3&&c>=8)||(pass==4&&c>=8))continue;
    if(pass==4)gm_surface_road3d(dc,&k,g->la0,g->lo0,g->la1,g->lo1,c);
    else if(c<9&&zmin<=2800)gm_map_road_quad3d(dc,&k,g->r0,g->z0,g->r1,g->z1,c,pass==1);
    else gm_map_piece3d(dc,&k,g->r0,g->z0,g->r1,g->z1,c,pass==1,pens);}
   gm_surface_end();}
  gm_aerial_draw(dc,&k,0);
  gm_map_scenery3d(dc,&k,cty,ctx);
 } else {
  /* Option C ARM-optimized Blended 3D Hybrid:
   * 1. Pre-softened 68/32 16-bit RGB565 AZR2 satellite + horizon mist (coarse-LOD fallback + 2x far step)
   * 2. Single-pass 3x3 varint decode -> SWAR 37.5%/25% stenciled translucent hardball roads
   * 3. Zero-conversion 16-bit SRCCOPY BitBlt -> crisp hardball lane paint -> backface-culled 3D buildings */
  int nsegs=0;
  tiles=1;gm_surface_grains=gm_surface_paint=0;
  for(ty=cty-1;ty<=cty+1;ty++)for(tx=ctx-1;tx<=ctx+1;tx++){
   GM_MAP_SLOT*s;const unsigned char*b;U32 p=2,end,nl;long long ox,oy;U32 size=gm_map_lv[2].size;
   if(!gm_map_tile_in_frustum(&k,ty,tx,size,3200))continue;
   s=gm_map_tile(2,ty,tx);
   if(!s)continue;b=s->raw;end=s->len;nl=b[0]|b[1]<<8;ox=(long long)gm_map_minlon+(long long)tx*size;oy=(long long)gm_map_minlat+(long long)ty*size;
   for(i=0;i<(int)nl&&p+4<=end;i++){int c=b[p],x=0,yy=0,pla=0,plo=0;U32 n,j;p+=4;n=gm_map_varint(b,&p,end);
    if(c>=8){for(j=0;j<n*2&&p<end;j++)gm_map_varint(b,&p,end);continue;}
    for(j=0;j<n&&p<end;j++){int la,lo;x+=gm_map_unzz(gm_map_varint(b,&p,end));yy+=gm_map_unzz(gm_map_varint(b,&p,end));
     la=(int)(oy+(((long long)yy*size)>>12));lo=(int)(ox+(((long long)x*size)>>12));
     if(j&&nsegs<1536){long long r0,z0,r1,z1;gm_map_to_cam(&k,pla,plo,&r0,&z0);gm_map_to_cam(&k,la,lo,&r1,&z1);
      if(!(z0<GM_MAP_NEAR&&z1<GM_MAP_NEAR)&&!(z0>3200&&z1>3200)){
       if(z0<GM_MAP_NEAR){r0=r1+(r0-r1)*(z1-GM_MAP_NEAR)/(z1-z0);z0=GM_MAP_NEAR;}
       if(z1<GM_MAP_NEAR){r1=r0+(r1-r0)*(z0-GM_MAP_NEAR)/(z0-z1);z1=GM_MAP_NEAR;}
       if(!((r0*3<-(z0*2+360)&&r1*3<-(z1*2+360))||(r0*3>(z0*2+360)&&r1*3>(z1*2+360)))){
        GM_3D_SEG*g=&segs[nsegs++];g->la0=pla;g->lo0=plo;g->la1=la;g->lo1=lo;g->cls=(unsigned char)c;
        g->r0=(int)r0;g->z0=(int)z0;g->r1=(int)r1;g->z1=(int)z1;
       }}}pla=la;plo=lo;}}
  }
  for(pass=0;pass<2;pass++)for(i=0;i<nsegs;i++){GM_3D_SEG*g=&segs[i];gm_map_road_quad3d_ex(dc,&k,g->r0,g->z0,g->r1,g->z1,g->cls,pass,1);}
  gm_aerial_commit3d(dc);
  gm_surface_begin();
  for(i=0;i<nsegs;i++){GM_3D_SEG*g=&segs[i];gm_surface_road3d(dc,&k,g->la0,g->lo0,g->la1,g->lo1,g->cls);}
  gm_surface_end();
  gm_map_scenery3d(dc,&k,cty,ctx);
 }
 gm_route_draw3d(dc,&k);   /* Active navigation ribbon stays legible above scenery/imagery. */

 /* the car: on the snapped road point, turned to its own heading (the camera eases after it) */
 {long long cr=0,cf=0;int car_lat=gm_map_car_lat3,car_lon=gm_map_car_lon3;if(car_lat||car_lon){gm_map_to_cam(&k,car_lat,car_lon,&cr,&cf);cf-=k.dist;}
  gm_map_car3d(dc,&k,cr,cf,gm_map_car_head-gm_map_heading);}
 gm_map_labels3d(dc,&k,cty,ctx);
 gm_places_draw3d(dc,&k);
 gm_route_destination3d(dc,&k);
 gm_map_render_tiles=tiles;gm_map_r3_lat=gm_map_clat;gm_map_r3_lon=gm_map_clon;gm_map_r3_head=gm_map_heading;gm_map_r3_cam=gm_map_cam;gm_map_dirty=0;
 gm_map_draw_tick=GetTickCount();
 if(!gm_map_have_fix())gm_map_find_street(gm_map_clat,gm_map_clon);gm_map_render_ms=gm_map_draw_tick-t0;}
#include "nav-places.c"
#include "nav-route.c"         /* 2.0.22: offline routing and guidance */
#include "nav-controls.c"
#include "nav-favorites.c"
#include "nav-search.c"
static void gm_map_draw(H dc){GM_MAP_VIEW v;
 if(!gm_map_ok){shape(dc,1,60,140,680,160,22,rgb(227,255,251),rgb(72,117,171),2);
  label(dc,gm_map_err==1?L("No map found. Put a .azmap file in the Maps folder on the USB stick."):gm_map_err==3?L("Not enough memory for the map."):L("The map file could not be read."),80,150,640,90,20,rgb(29,61,99),1);
  label(dc,L("Maps are made on the PC from OpenStreetMap (build_azmap.py)."),80,240,640,40,15,rgb(29,61,99),0);return;}
 if(gm_srch_open){if(gm_map_cache.dc)BitBlt(dc,0,GM_MAP_Y0,GM_MAP_W,GM_MAP_H,gm_map_cache.dc,0,0,0x00cc0020);gm_map_search_draw(dc);return;}
 if(gm_map_3d){if(gm_map_dirty||!gm_map_cache.dc)gm_map_render3d(dc);if(gm_map_cache.dc)BitBlt(dc,0,GM_MAP_Y0,GM_MAP_W,GM_MAP_H,gm_map_cache.dc,0,0,0x00cc0020);goto overlay;}
 if(gm_map_dirty||!gm_map_cache.dc)gm_map_render(dc);
 gm_map_view(&v,gm_map_clat,gm_map_clon,gm_map_zoom);
 /* the cached picture, shifted by how far the view moved since it was drawn */
 if(gm_map_cache.dc){int dx=gm_map_sx(&v,gm_map_r_lon)-GM_MAP_W/2,dy=gm_map_sy(&v,gm_map_r_lat)-GM_MAP_H/2;BitBlt(dc,dx,GM_MAP_Y0+dy,GM_MAP_W,GM_MAP_H,gm_map_cache.dc,0,0,0x00cc0020);}
 /* the car */
 if(gm_map_have_fix()){int cx=gm_map_sx(&v,gm_map_car_lon3?gm_map_car_lon3:gm_map_car_lon()),cy=GM_MAP_Y0+gm_map_sy(&v,gm_map_car_lat3?gm_map_car_lat3:gm_map_car_lat()),h=gm_map_car_head,k;POINT p[4];
  static const short sn[37]={0,174,342,500,643,766,866,940,985,1000,985,940,866,766,643,500,342,174,0,-174,-342,-500,-643,-766,-866,-940,-985,-1000,-985,-940,-866,-766,-643,-500,-342,-174,0};
  int s,c,a[4][2]={{0,-16},{-10,12},{0,6},{10,12}};h=((h%360)+360)%360;s=sn[h/10];c=sn[(h/10+9)%36];   /* heading clockwise from north; 10 degree steps */
  for(k=0;k<4;k++){p[k].x=cx+(a[k][0]*c-a[k][1]*s)/1000;p[k].y=cy+(a[k][0]*s+a[k][1]*c)/1000;}
  {H br=CreateSolidBrush(rgb(41,98,255)),pn=CreatePen(0,2,rgb(255,255,255)),ob,op;if(br&&pn){ob=SelectObject(dc,br);op=SelectObject(dc,pn);Polygon(dc,p,4);SelectObject(dc,op);SelectObject(dc,ob);}if(br)DeleteObject(br);if(pn)DeleteObject(pn);}}
overlay:
 gm_map_button(dc,724,60,0,L("Zoom in"),0);gm_map_button(dc,724,124,1,L("Zoom out"),0);gm_map_button(dc,724,188,2,L("Center"),gm_map_follow);gm_map_button(dc,724,252,-1,gm_map_3d?L("2D"):L("3D"),gm_map_3d);
 if(gm_route_active)gm_map_button(dc,724,316,4,L("End"),0);else if(!gm_map_follow&&!gm_map_3d)gm_map_button(dc,724,316,5,L("Go"),0);
 if(!gm_map_follow&&!gm_map_3d&&!gm_route_active){POINT c[2];H pn=CreatePen(0,3,GM_MAP_RGB(220,46,42)),op;if(pn){op=SelectObject(dc,pn);c[0].x=GM_MAP_W/2-12;c[0].y=GM_MAP_Y0+GM_MAP_H/2;c[1].x=GM_MAP_W/2+12;c[1].y=c[0].y;Polyline(dc,c,2);c[0].x=c[1].x=GM_MAP_W/2;c[0].y=GM_MAP_Y0+GM_MAP_H/2-12;c[1].y=GM_MAP_Y0+GM_MAP_H/2+12;Polyline(dc,c,2);SelectObject(dc,op);DeleteObject(pn);}}   /* destination cross-hair */
 gm_route_guidance_draw(dc);
 gm_map_layer_button(dc);
 gm_map_speed_draw(dc);
 gm_map_search_btn_draw(dc);
 gm_map_clock_draw(dc);
 gm_map_favorites_draw(dc);
}
static void gm_map_zoom_by(int d){int z=gm_map_zoom+d;
 if(gm_map_3d){int c=gm_map_cam-d;if(c<0)c=0;if(c>4)c=4;if(c!=gm_map_cam){gm_map_cam=c;gm_map_dirty=1;gm_ui_sound(GM_SFX_SELECT);}return;}if(z<0)z=0;if(z>=GM_MAP_ZOOMS)z=GM_MAP_ZOOMS-1;if(z!=gm_map_zoom){gm_map_zoom=z;gm_map_dirty=1;gm_ui_sound(GM_SFX_SELECT);}}
static void gm_map_tap(int x,int y){
 if(!gm_map_ok)return;
 if(gm_srch_open){gm_map_search_tap(x,y);return;}
 if(gm_map_favorites_tap(x,y))return;
 if(gm_map_search_tap(x,y))return;
 if(gm_map_layer_hit(x,y)){gm_map_layer_toggle();return;}
 if(x>=724&&x<784&&y>=60&&y<116){gm_map_zoom_by(1);return;}
 if(x>=724&&x<784&&y>=124&&y<180){gm_map_zoom_by(-1);return;}
 if(x>=724&&x<784&&y>=316&&y<372){
  if(gm_route_active){gm_route_end();gm_map_dirty=1;controller_status=L("Navigation ended.");gm_ui_sound(GM_SFX_SELECT);return;}
  if(!gm_map_follow&&!gm_map_3d){if(!gm_map_have_fix()){controller_status=L("Need a GPS fix to plan a route.");return;}
   controller_status=L("Planning the route...");
   if(gm_route_start(gm_map_car_lat3?gm_map_car_lat3:gm_map_car_lat(),gm_map_car_lon3?gm_map_car_lon3:gm_map_car_lon(),gm_map_clat,gm_map_clon)){gm_map_follow=1;gm_map_dirty=1;controller_status=L("Route ready.");gm_ui_sound(GM_SFX_SELECT);}
   else controller_status=gm_rt_err==1?L("No route file (.azroute) in the Maps folder."):gm_rt_err==4?L("No road near the start or the destination."):gm_rt_err==6?L("Route too long for this unit's memory."):L("No route found.");}
  return;}
 if(x>=724&&x<784&&y>=252&&y<308){gm_map_3d=!gm_map_3d;gm_map_follow=1;gm_map_dirty=1;gm_ui_sound(GM_SFX_SELECT);return;}
 if(x>=724&&x<784&&y>=188&&y<244){gm_map_follow=1;gm_map_dirty=1;gm_ui_sound(GM_SFX_SELECT);if(!gm_map_have_fix())controller_status=L("Waiting for a GPS fix.");return;}}
static void gm_map_press(int x,int y){gm_map_down=gm_map_ok&&!gm_favorites_open&&!gm_srch_open&&!gm_map_3d&&!gm_map_layer_hit(x,y)&&!gm_map_search_btn_hit(x,y)&&y>=GM_MAP_Y0&&y<GM_NAV_TOP&&x<716;gm_map_drag=0;gm_map_px0=x;gm_map_py0=y;gm_map_lat0=gm_map_clat;gm_map_lon0=gm_map_clon;}
static int gm_map_move(int x,int y){GM_MAP_VIEW v;int dx=x-gm_map_px0,dy=y-gm_map_py0;
 if(!gm_map_down)return 0;if(!gm_map_drag&&dx*dx+dy*dy<100)return 0;gm_map_drag=1;gm_map_follow=0;
 gm_map_view(&v,gm_map_lat0,gm_map_lon0,gm_map_zoom);gm_map_clon=gm_map_lon0-(int)((long long)dx*v.span/GM_MAP_W);
 gm_map_clat=gm_map_lat0+(int)((long long)dy*v.span*v.cosq/((long long)GM_MAP_W*16384));return 1;}
static int gm_map_release(void){int d=gm_map_drag;gm_map_down=gm_map_drag=0;if(d)gm_map_dirty=1;return d;}

#undef label

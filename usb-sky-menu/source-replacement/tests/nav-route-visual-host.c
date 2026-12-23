/* Real Georgia routes: compare the route-only raster with the complete map
 * to catch scenery hiding navigation. Separate fixtures check camera clipping. */
#define main map_visual_main
#include "nav-map-host.c"
#undef main
static SURF ribbon;
static int is_blue(U32 c){return (c&0xffffff)==gm_theme(GM_T_ROUTE);}
static int coverage(int three,int*expected){
 SURF*full=(SURF*)gm_map_cache.dc;int x,y,seen=0,want=0;
 for(y=three?82:20;y<GM_MAP_H-74;y++)for(x=20;x<710;x++){
  if(three&&gm_route_pin_visible&&x>=gm_route_pin_bounds.left&&x<=gm_route_pin_bounds.right&&y>=gm_route_pin_bounds.top&&y<=gm_route_pin_bounds.bottom)continue;
  if(three&&gm_route_pin_label_visible&&x>=gm_route_pin_label_bounds.left&&x<=gm_route_pin_label_bounds.right&&y>=gm_route_pin_label_bounds.top&&y<=gm_route_pin_label_bounds.bottom)continue;
  if(three&&gm_route_pin_visible&&abs(x-gm_route_pin_x)<=2&&y>gm_route_pin_tip_y&&y<=gm_route_pin_ground_y)continue;
  if(three&&x>gm_map_car_bounds.left-12&&x<gm_map_car_bounds.right+12&&y>gm_map_car_bounds.top-12&&y<gm_map_car_bounds.bottom+16)continue;
  if(is_blue(ribbon.px[y*800+x])){want++;if(is_blue(full->px[y*800+x]))seen++;}
 }*expected=want;return want?seen*100/want:100;
}
static void camera(GM_MAP_CAM*k){
 k->lat=gm_map_clat;k->lon=gm_map_clon;k->cosq=gm_map_cos[gm_map_clat/1000000];
 k->s=gm_map_sin(gm_map_heading);k->c=gm_map_cosd(gm_map_heading);
 k->dist=gm_theme_camera_distance(gm_map_cam_pct[gm_map_cam]);k->height=gm_theme_camera_height(gm_map_cam_pct[gm_map_cam]);
}
static int check_frame(int three,int cam,const char*prefix,const char*tag){
 GM_MAP_CAM k;GM_MAP_VIEW v;int want,percent;char name[500];
 gm_map_3d=three;gm_map_cam=cam;gm_map_zoom=9;gm_map_dirty=1;
 memset(screen.px,0,800*480*4);gm_map_draw((H)&screen);
 memset(ribbon.px,0,800*GM_MAP_H*4);
 if(three){camera(&k);gm_route_draw3d((H)&ribbon,&k);}
 else{gm_map_view(&v,gm_map_clat,gm_map_clon,gm_map_zoom);gm_route_draw2d((H)&ribbon,&v);}
 percent=coverage(three,&want);
 printf("%s %s cam=%d remaining=%u referencePixels=%d visible=%d%%\n",tag,three?"3D":"2D",cam,gm_route_npts-gm_route_at,want,percent);
 snprintf(name,sizeof name,"%s-%s-%s-%d.ppm",prefix,tag,three?"3d":"2d",cam);save(name);
 return want>30&&percent>=85;
}
int main(int argc,char**argv){
 static const int trips[4][4]={{33755000,-84390000,33784500,-84383000},{33755000,-84390000,32840700,-83632400},{33755000,-84390000,32080900,-81091200},{GM_MAP_START_LAT,GM_MAP_START_LON,33473500,-81991600}};
 static const char*names[4]={"midtown","macon","savannah","fort-gordon"};int trip,i,fails=0,frames=0;char tag[80];
 if(argc<4)return 2;if(argc>4){gm_map_style=atoi(argv[4]);if(gm_map_style<0||gm_map_style>3)return 2;}map_path=argv[1];route_path=argv[2];
 screen.w=ribbon.w=800;screen.h=480;ribbon.h=GM_MAP_H;screen.px=calloc(800*480,4);ribbon.px=calloc(800*GM_MAP_H,4);
 if(!gm_map_open())return 3;
 for(trip=0;trip<4;trip++){U32 samples[5],count=3,maxgap=0;
  if(!gm_route_start(trips[trip][0],trips[trip][1],trips[trip][2],trips[trip][3])){printf("FAIL route %s\n",names[trip]);fails++;continue;}
  for(i=1;i<(int)gm_route_npts;i++){U32 d=gm_rt_dist(gm_route_pts[i-1][0],gm_route_pts[i-1][1],gm_route_pts[i][0],gm_route_pts[i][1]);if(d>maxgap)maxgap=d;}
  if(maxgap>25000||gm_route_npts<8){printf("FAIL disconnected path %s gap=%u\n",names[trip],maxgap);fails++;continue;}
  printf("%s: %u points, %u turns, max segment %u m\n",names[trip],gm_route_npts,gm_route_nturns,maxgap);
  samples[0]=0;samples[1]=gm_route_npts/2;samples[2]=gm_route_npts>8?gm_route_npts-8:0;
  if(!trip){samples[count++]=gm_route_turns[1].pt;samples[count++]=gm_route_turns[3].pt;}
  for(i=0;i<(int)count;i++){U32 at=samples[i],next=at+1;int heading;
   while(next+1<gm_route_npts&&gm_rt_dist(gm_route_pts[at][0],gm_route_pts[at][1],gm_route_pts[next][0],gm_route_pts[next][1])<5)next++;
   heading=gm_rt_bearing(gm_route_pts[at][0],gm_route_pts[at][1],gm_route_pts[next][0],gm_route_pts[next][1]);
   gm_gps_state=GM_GPS_LIVE;gm_gps_fix=2;gm_gps_lat36=(int)((long long)gm_route_pts[at][0]*36/10);gm_gps_lon36=(int)((long long)gm_route_pts[at][1]*36/10);gm_gps_heading10=heading*10;gm_gps_speed10=100;gm_gps_seq_seen++;
   gm_map_poll();gm_map_car_lat3=gm_map_clat=gm_route_pts[at][0];gm_map_car_lon3=gm_map_clon=gm_route_pts[at][1];gm_map_car_head=gm_map_heading=heading;gm_route_at=at;gm_route_progress(gm_map_clat,gm_map_clon);
   snprintf(tag,sizeof tag,"%s-%d",names[trip],i);
   if(!check_frame(0,2,argv[3],tag))fails++;frames++;
   if(!check_frame(1,2,argv[3],tag))fails++;frames++;
   if(!check_frame(1,4,argv[3],tag))fails++;frames++;
  }
 }
 /* Independently known projection: north from 200 udeg behind the camera's
  * target to 600 ahead, then 600 east. The corner is at (400,136), with a
  * horizontal outgoing leg; (500,220) must remain outside the ribbon. */
 {GM_MAP_CAM k={0,0,16384,0,16384,520,150};
  gm_route_active=1;gm_route_at=0;gm_route_npts=3;
  gm_route_pts[0][0]=-200;gm_route_pts[0][1]=0;gm_route_pts[1][0]=600;gm_route_pts[1][1]=0;gm_route_pts[2][0]=600;gm_route_pts[2][1]=600;
  memset(ribbon.px,0,800*GM_MAP_H*4);gm_route_draw3d((H)&ribbon,&k);
  if(!is_blue(ribbon.px[200*800+400])||!is_blue(ribbon.px[136*800+500])||!is_blue(ribbon.px[136*800+700])||is_blue(ribbon.px[220*800+500])){printf("FAIL independently projected right turn\n");fails++;}
 }
 {GM_MAP_CAM k={33755000,-84390000,0,0,16384,520,150};int x,y,n=0;k.cosq=gm_map_cos[33];
  gm_route_active=1;gm_route_at=0;gm_route_npts=2;
  gm_route_pts[0][0]=k.lat-2000;gm_route_pts[1][0]=k.lat-1000;gm_route_pts[0][1]=gm_route_pts[1][1]=k.lon;
  memset(ribbon.px,0,800*GM_MAP_H*4);gm_route_draw3d((H)&ribbon,&k);
  for(i=0;i<800*GM_MAP_H;i++)if(is_blue(ribbon.px[i]))n++;if(n){printf("FAIL behind-camera ribbon\n");fails++;}
  gm_route_pts[1][0]=k.lat+2000;memset(ribbon.px,0,800*GM_MAP_H*4);gm_route_draw3d((H)&ribbon,&k);n=0;
  for(y=0;y<GM_MAP_H;y++)for(x=0;x<800;x++)if(is_blue(ribbon.px[y*800+x])){n++;if(y<GM_MAP_HORIZON){fails++;y=GM_MAP_H;break;}}
  if(!n){printf("FAIL near-plane crossing\n");fails++;}
  gm_route_end();memset(ribbon.px,0,800*GM_MAP_H*4);gm_route_draw3d((H)&ribbon,&k);
  for(i=0;i<800*GM_MAP_H;i++)if(is_blue(ribbon.px[i])){printf("FAIL ended route remains visible\n");fails++;break;}
 }
 printf("%s: %d real-route frames; clipping and route-end checks; failures=%d\n",fails?"FAILED":"ALL PASS",frames,fails);
 return fails!=0;
}

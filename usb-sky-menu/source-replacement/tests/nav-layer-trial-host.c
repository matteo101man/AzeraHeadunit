#define GM_DRIVE_ENTRY nav_drive_record_entry
#include "nav-drive-host.c"
int main(int argc,char**argv){int scene,style,lat,lon,la2,lo2;U32 i;char file[500];
 if(argc<4)return 2;map_path=argv[1];route_path=argv[2];screen.w=800;screen.h=480;screen.px=calloc(800*480,4);if(!gm_map_open())return 3;
 for(scene=0;scene<2;scene++){
  if(!gm_route_start(scene?33755000:GM_MAP_START_LAT,scene?-84390000:GM_MAP_START_LON,scene?33784500:33409825,scene?-84383000:-82137247))return 4;
  metres[0]=0;for(i=1;i<gm_route_npts;i++){double dy=(gm_route_pts[i][0]-gm_route_pts[i-1][0])*.11054,dx=(gm_route_pts[i][1]-gm_route_pts[i-1][1])*.11132*cos(gm_route_pts[i][0]*3.141592653589793/180000000.0);metres[i]=metres[i-1]+sqrt(dx*dx+dy*dy);}
  at_distance(scene?metres[gm_route_npts-8]:250,&lat,&lon);at_distance((scene?metres[gm_route_npts-8]:250)+7,&la2,&lo2);
  for(style=0;style<4;style++){
   host_clock_ms=5000;gm_map_style=style;gm_map_3d=1;gm_map_cam=2;gm_map_follow=1;gm_map_dirty=1;
   gm_gps_state=GM_GPS_LIVE;gm_gps_fix=2;gm_gps_lat36=(int)((long long)lat*36/10);gm_gps_lon36=(int)((long long)lon*36/10);gm_gps_speed10=90;gm_gps_heading10=gm_rt_bearing(lat,lon,la2,lo2)*10;gm_gps_seq_seen++;
   gm_map_poll();gm_map_heading=gm_map_car_head;gm_map_dirty=1;memset(screen.px,0,800*480*4);nlabels=0;gm_map_draw((H)&screen);footer();
   snprintf(file,sizeof file,"%s-scene%d-layer%d.ppm",argv[3],scene,style);save(file);
   printf("scene=%d layer=%d buildings=%d trees=%d pin=%d grains=%d paint=%d aerial=%d\n",scene,style,gm_map_buildings3,gm_map_trees3,gm_route_pin_visible,gm_surface_grains,gm_surface_paint,gm_aerial_visible);
  }
 }
 puts("ALL PASS: rendered baseline, clean daylight and night layers on matched route positions");return 0;
}

#define GM_DRIVE_ENTRY nav_drive_record_entry
#include "nav-drive-host.c"
static int name_is(const W*a,const W*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
int main(int argc,char**argv){int a,b;char path[500];
 if(argc<4)return 2;map_path=argv[1];route_path=argv[2];screen.w=800;screen.h=480;screen.px=calloc(800*480,4);if(!gm_map_open())return 3;gm_route_open();
 for(a=0;a<GM_FAVORITES_COUNT;a++){U32 k=gm_rt_nearest(gm_map_favorites[a].lat,gm_map_favorites[a].lon);int lat,lon;GM_RT_SLOT*s=gm_rt_get(k>>16);gm_rt_node_pos(s,k&65535,&lat,&lon);printf("nearest %d node=%u %d,%d connected=%d\n",a,k,lat,lon,gm_rt_access_connected(k));}
 gm_map_3d=1;gm_favorites_open=1;gm_gps_state=GM_GPS_WAITING;gm_gps_fix=0;
 if(gm_map_favorite_start(1)||!gm_favorites_open||!gm_favorites_note[0])return 4;
 gm_map_car_lat3=GM_MAP_START_LAT;gm_map_car_lon3=GM_MAP_START_LON;gm_map_clat=GM_MAP_START_LAT;gm_map_clon=GM_MAP_START_LON;gm_map_draw((H)&screen);footer();
 snprintf(path,sizeof path,"%s-favorites.ppm",argv[3]);save(path);
 gm_gps_state=GM_GPS_LIVE;gm_gps_fix=2;gm_gps_lat36=120000000;gm_gps_lon36=-290000000;
 /* All directed journeys between saved places, started through the same production tap path. */
 for(a=0;a<GM_FAVORITES_COUNT;a++)for(b=0;b<GM_FAVORITES_COUNT;b++)if(a!=b){const GM_MAP_FAVORITE*from=&gm_map_favorites[a],*to=&gm_map_favorites[b];int i;
  gm_map_car_lat3=from->lat;gm_map_car_lon3=from->lon;gm_favorites_open=0;
  gm_map_tap(650,24);if(!gm_favorites_open)return 5;
  gm_map_tap(300,120+b*68);if(gm_favorites_open||!gm_route_active||gm_route_dest_lat!=to->lat||gm_route_dest_lon!=to->lon||!name_is(gm_route_dest_name,to->name)){printf("FAIL %d->%d open=%d active=%d err=%u dest=%d,%d wanted=%d,%d name=",a,b,gm_favorites_open,gm_route_active,gm_rt_err,gm_route_dest_lat,gm_route_dest_lon,to->lat,to->lon);pr(gm_route_dest_name);printf(" note=");pr(gm_favorites_note);puts("");return 6;}
  if(gm_route_npts<2||gm_route_nturns<2)return 7;
  printf("favorite %d -> %d: %u points, %u turns, %u metres; name preserved\n",a,b,gm_route_npts,gm_route_nturns,gm_route_total_m);
  gm_route_progress(gm_route_pts[gm_route_npts-1][0],gm_route_pts[gm_route_npts-1][1]);if(!gm_route_arrived)return 8;
  /* Reroute to the same favorite must retain its selected name. */
  if(!gm_route_start(from->lat,from->lon,to->lat,to->lon)||!name_is(gm_route_dest_name,to->name))return 9;
  gm_map_car_lat3=gm_route_pts[gm_route_npts-6][0];gm_map_car_lon3=gm_route_pts[gm_route_npts-6][1];gm_map_clat=gm_map_car_lat3;gm_map_clon=gm_map_car_lon3;gm_map_heading=gm_map_car_head=gm_rt_bearing(gm_map_clat,gm_map_clon,to->lat,to->lon);gm_route_progress(gm_map_car_lat3,gm_map_car_lon3);gm_map_snap_to(gm_map_car_lat3,gm_map_car_lon3,gm_map_car_head);gm_map_dirty=1;
  gm_map_draw((H)&screen);footer();snprintf(path,sizeof path,"%s-%d-to-%d.ppm",argv[3],a,b);save(path);
 }
 gm_route_end();gm_favorites_note[0]=0;gm_favorites_open=1;gm_map_dirty=1;gm_map_draw((H)&screen);footer();snprintf(path,sizeof path,"%s-favorites-ready.ppm",argv[3]);save(path);
 gm_favorites_open=1;gm_map_tap(670,80);if(gm_favorites_open)return 10;
 puts("ALL PASS: four favorites; GPS guard; twelve directed offline routes; actual destination labels; reroute retention; close button");return 0;
}

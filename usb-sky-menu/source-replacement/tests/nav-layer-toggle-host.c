#define GM_DRIVE_ENTRY nav_drive_record_entry
#include "nav-drive-host.c"
int main(int argc,char**argv){int i,view;char path[500];U32 points,turns;
 if(argc<4)return 2;map_path=argv[1];route_path=argv[2];screen.w=800;screen.h=480;screen.px=calloc(800*480,4);if(!gm_map_open()||!gm_aerial_load())return 3;
 for(i=0;i<3;i++){const GM_MAP_FAVORITE*f=&gm_map_favorites[i];
  if(f->lat<gm_aerial_south||f->lat>gm_aerial_north||f->lon<gm_aerial_west||f->lon>gm_aerial_east)return 4;
  if(!gm_route_start(GM_MAP_START_LAT,GM_MAP_START_LON,f->lat,f->lon))return 5;
  controller_copy(gm_route_dest_name,f->name);points=gm_route_npts;turns=gm_route_nturns;
  gm_map_clat=gm_map_car_lat3=f->lat;gm_map_clon=gm_map_car_lon3=f->lon;gm_map_heading=gm_map_car_head=0;gm_map_zoom=9;gm_map_follow=1;
  for(view=0;view<2;view++){
   gm_map_style=1;gm_map_3d=view;gm_map_tap(80,380);if(gm_map_style!=3||gm_map_3d!=view)return 6;
   gm_map_dirty=1;gm_map_draw((H)&screen);footer();if(!gm_aerial_visible||!gm_route_active||gm_route_npts!=points||gm_route_nturns!=turns)return 7;
   snprintf(path,sizeof path,"%s-place%d-%dd.ppm",argv[3],i,view?3:2);save(path);
   gm_map_tap(80,380);if(gm_map_style!=1||gm_aerial_visible||!gm_route_active)return 8;
  }
 }
 gm_map_style=3;gm_map_clat=33755000;gm_map_clon=-84390000;gm_map_dirty=1;gm_map_draw((H)&screen);if(gm_aerial_visible)return 9;
 puts("ALL PASS: Satellite toggle on/off in 2D and 3D; all three favorites in imagery coverage; route and view preserved; vector fallback outside coverage");return 0;
}

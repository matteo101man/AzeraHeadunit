#define main map_visual_main
#include "nav-map-host.c"
#undef main
static U32 pixels_hash(void){U32 h=2166136261u;int i;for(i=0;i<800*480;i++){h^=screen.px[i];h*=16777619u;}return h;}
int main(void){GM_MAP_CAM k={0,0,16384,0,16384,520,150};POINT ring[4]={{-1000,-1000},{1000,-1000},{1000,1000},{-1000,1000}};U32 first=0;int pass;
 screen.w=800;screen.h=480;screen.px=calloc(800*480,4);
 if(gm_map_area_color(9)==gm_map_fill[8])return 1;
 for(pass=0;pass<2;pass++){
  memset(screen.px,0,800*480*4);gm_surface_begin();gm_surface_parking3d((H)&screen,&k,ring,4);
  if(gm_surface_parking_count!=1||gm_surface_grains<10||gm_surface_paint<1)return 2;
  if(gm_surface_grains>6000||gm_surface_paint>1200)return 3;
  if(pass&&pixels_hash()!=first)return 4;first=pixels_hash();gm_surface_end();
 }
 gm_surface_begin();gm_surface_road3d((H)&screen,&k,0,0,1000,0,6);
 if(gm_surface_grains<1||gm_surface_paint<1)return 5;gm_surface_end();
 puts("ALL PASS: distinct asphalt/parking palette; clipped parking footprint; stable world texture; stall/lane paint; bounded grain");return 0;
}

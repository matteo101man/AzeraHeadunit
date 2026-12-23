/* Geometry checks use the production scenery functions and software GDI. */
#define main map_visual_main
#include "nav-map-host.c"
#undef main
int main(void){
 POINT ring[6]={{0,0},{60,0},{60,20},{20,20},{20,60},{0,60}},reverse[6];
 long long z[6]={1000,1000,1000,1000,1000,1000};int winding,i,j;
 for(winding=0;winding<2;winding++){
  long long area=0;const POINT*p=winding?reverse:ring;
  for(i=0;i<6;i++)reverse[i]=ring[5-i];gm_scenery_count=0;
  gm_scenery_roof(p,p,z,6);if(gm_scenery_count!=4)return 1;
  for(i=0;i<gm_scenery_count;i++){GM_SCENE_FACE*f=&gm_scenery[i];long long a=gm_scenery_cross(&f->p[0],&f->p[1],&f->p[2]);int cx=0,cy=0;
   area+=a<0?-a:a;for(j=0;j<3;j++){cx+=f->p[j].x;cy+=f->p[j].y;}
   if(!gm_scenery_inside(cx/3,cy/3,p,6))return 2;
  }if(area!=4000)return 3;
 }
 if(!gm_scenery_inside(10,40,ring,6)||gm_scenery_inside(40,40,ring,6))return 4;
 {GM_MAP_CAM k={0};k.height=150;k.dist=520;
  gm_scenery_count=gm_map_trees3=0;gm_scenery_tree(&k,0,100,80);
  if(gm_scenery_count||gm_map_trees3)return 5;
  gm_scenery_tree(&k,0,1000,80);if(gm_map_trees3!=1||gm_scenery_count!=4)return 6;
  gm_scenery_tree(&k,1000000,1000,80);if(gm_map_trees3!=1)return 7;
 }
 {W text[48];gm_map_short_name(text,"Peachtree Street Northeast");if(text[10]!='S'||text[11]!='t'||text[13]!='N'||text[14]!='E'||text[15])return 8;}
 {SURF icon={64,64,0,0,0,0};U32 uturn;icon.px=calloc(64*64,4);
  gm_route_arrow((H)&icon,0,0,GM_TURN_UTURN);uturn=icon.px[44*64+36];
  memset(icon.px,0,64*64*4);gm_route_arrow((H)&icon,0,0,GM_TURN_STRAIGHT);
  if(!uturn||icon.px[44*64+36])return 9;
 }
 puts("ALL PASS: concave roofs in both windings; woodland containment; clipped trees; abbreviated street names");return 0;
}

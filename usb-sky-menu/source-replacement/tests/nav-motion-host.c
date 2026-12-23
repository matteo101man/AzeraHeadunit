#define main map_visual_main
#include "nav-map-host.c"
#undef main
static int same_name(const W*a,const W*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
int main(void){int i,roll,parts[7]={0},bmin=100,bmax=-100;long long x,y,z,x0,y0,z0;U32 now=1000;
 GM_CAR_FACE f={1,CP_CHROME,{{100,155,69}},4};
 if(GM_MAP_Y0!=0||GM_MAP_H!=424)return 1;
 for(i=0;i<GM_CAR_FACES;i++)parts[gm_car_faces[i].part]++;
 for(i=1;i<=6;i++)if(!parts[i])return 2;
 gm_gps_lat36=120000000;gm_gps_lon36=-290000000;gm_gps_state=GM_GPS_LIVE;gm_gps_fix=2;gm_gps_speed10=90;gm_map_car_head=0;gm_car_animate(now);
 for(i=0;i<20;i++){gm_car_animate(now+=50);if(gm_car_bounce<bmin)bmin=gm_car_bounce;if(gm_car_bounce>bmax)bmax=gm_car_bounce;}
 if(gm_car_roll==0||bmin>=0||bmax<=0)return 3;
 gm_map_car_head=20;gm_car_animate(now+=100);if(gm_car_steer<=0)return 4;
 gm_map_car_head=0;gm_car_animate(now+=100);if(gm_car_steer>=0)return 5;
 gm_car_roll=0;gm_car_steer=0;gm_car_vertex(&f,0,&x0,&y0,&z0);gm_car_roll=90;gm_car_vertex(&f,0,&x,&y,&z);
 if(y<=y0||z>=z0)return 6; /* top of a rolling tyre moves forward */
 gm_car_roll=0;gm_car_steer=25;gm_car_vertex(&f,0,&x,&y,&z);if(x==x0&&y==y0)return 7;
 gm_gps_speed10=0;for(i=0;i<30;i++)gm_car_animate(now+=50);roll=gm_car_roll;
 gm_car_animate(now+=100);if(gm_car_roll!=roll||gm_car_steer||gm_car_bounce||gm_car_lean)return 8;
 gm_route_name_destination(33409825,-82137247);if(!same_name(gm_route_dest_name,L("Fort Eisenhower Commissary")))return 9;
 gm_route_name_destination(0,0);if(!same_name(gm_route_dest_name,L("Map point 0, 0")))return 10;
 puts("ALL PASS: full-height map; four articulated rolling wheels and two axles; left/right steering; body bounce; parked settling; actual offline destination name and unnamed-point fallback");return 0;
}

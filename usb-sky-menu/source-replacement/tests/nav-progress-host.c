#define main map_visual_main
#include "nav-map-host.c"
#undef main
int main(void){int a,b,c,plain;
 gm_route_active=1;gm_route_npts=3;gm_route_nturns=3;gm_route_at=0;gm_route_next_turn=1;
 gm_route_pts[0][0]=1000000;gm_route_pts[0][1]=1000000;
 gm_route_pts[1][0]=1001000;gm_route_pts[1][1]=1000000;
 gm_route_pts[2][0]=1001000;gm_route_pts[2][1]=1001000;
 gm_route_turns[0].pt=0;gm_route_turns[1].pt=1;gm_route_turns[2].pt=2;
 gm_route_progress(1000250,1000000);a=gm_route_left_m;
 if(gm_route_next_turn!=1||gm_route_to_turn_m<80||gm_route_to_turn_m>85)return 1;
 gm_route_progress(1000750,1000000);b=gm_route_left_m;
 if(gm_route_next_turn!=1||gm_route_to_turn_m<25||gm_route_to_turn_m>30||a-b<52||a-b>59)return 2;
 gm_route_progress(1001000,1000000);c=gm_route_left_m;
 if(gm_route_next_turn!=2||c<108||c>113||gm_route_arrived)return 3;
 gm_route_at=0;gm_route_next_turn=1;gm_route_progress(1000500,1000000);plain=gm_route_left_m;
 gm_route_progress(1000500,1000200);if(gm_route_left_m-plain<19||gm_route_left_m-plain>25)return 4;
 gm_route_progress(1001000,1000990);if(!gm_route_arrived||gm_route_left_m>3)return 5;
 printf("ALL PASS: continuous segment progress %d -> %d -> %d m; no early turn; rejoin distance; arrival\n",a,b,c);return 0;
}

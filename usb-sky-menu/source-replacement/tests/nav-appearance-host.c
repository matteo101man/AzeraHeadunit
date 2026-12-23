#define main map_visual_main
#include "nav-map-host.c"
#undef main
static int blue(U32 c){return c==gm_theme(GM_T_ROUTE);}
static void clear(void){memset(screen.px,0,800*480*4);screen.pen=screen.brush=0;screen.penw=0;}
int main(int argc,char**argv){int i,y,width=0;GM_MAP_CAM k={0,0,16384,0,16384,520,150};GM_MAP_VIEW v;
 screen.w=800;screen.h=480;screen.px=calloc(800*480,4);
 for(i=0;i<GM_CAR_FACES;i++)if(gm_car_faces[i].col==CP_SHADOW)return 1;
 clear();gm_map_car3d((H)&screen,&k,0,0,0);for(i=0;i<800*480;i++)if(screen.px[i]==gm_car_pal[CP_SHADOW])return 2;
 gm_route_active=1;gm_route_at=0;gm_route_npts=2;gm_route_pts[0][0]=gm_route_pts[1][0]=0;gm_route_pts[0][1]=-1000;gm_route_pts[1][1]=1000;
 clear();gm_map_view(&v,0,0,9);gm_route_draw2d((H)&screen,&v);
 for(y=0;y<GM_MAP_H;y++)if(blue(screen.px[y*800+400]))width++;
 if(width!=3){printf("FAIL 2D width %d\n",width);return 3;}
 gm_route_pts[0][0]=gm_route_pts[1][0]=600;gm_route_pts[0][1]=0;gm_route_pts[1][1]=600;
 clear();gm_route_draw3d((H)&screen,&k);width=0;for(y=0;y<GM_MAP_H;y++)if(blue(screen.px[y*800+500]))width++;
 if(width<2||width>7){printf("FAIL 3D width %d\n",width);return 4;}
 clear();gm_route_arrow((H)&screen,0,0,GM_TURN_RIGHT);
 if(!screen.px[35*800+20]||!screen.px[20*800+30]||screen.px[40*800+40])return 5;
 clear();gm_route_arrow((H)&screen,0,0,GM_TURN_LEFT);
 if(!screen.px[35*800+32]||!screen.px[20*800+22]||screen.px[40*800+12])return 6;
 clear();gm_route_dest_lat=gm_route_dest_lon=0;gm_route_destination3d((H)&screen,&k);
 if(!gm_route_pin_visible||gm_route_pin_x!=400||abs(gm_route_pin_tip_y-141)>1||gm_route_pin_tip_y>=gm_route_pin_ground_y)return 7;
 gm_route_dest_lon=100;gm_route_destination3d((H)&screen,&k);
 if(!gm_route_pin_visible||abs(gm_route_pin_x-528)>2)return 8;
 gm_route_dest_lon=0;gm_route_dest_lat=100;k.s=16384;k.c=0;gm_route_destination3d((H)&screen,&k);
 if(!gm_route_pin_visible||gm_route_pin_x>=400)return 9;
 k.s=0;k.c=16384;gm_route_dest_lat=-10000;gm_route_destination3d((H)&screen,&k);if(gm_route_pin_visible)return 10;
 gm_route_dest_lat=0;gm_route_dest_lon=10000;gm_route_destination3d((H)&screen,&k);if(gm_route_pin_visible)return 11;
 gm_route_end();gm_route_destination3d((H)&screen,&k);if(gm_route_pin_visible)return 12;
 if(argc>1){static const W*names[]={L("Continue"),L("Bear right"),L("Turn right"),L("Sharp right"),L("U-turn"),L("Sharp left"),L("Turn left"),L("Bear left")};
  clear();for(i=0;i<8;i++){int x=40+(i%4)*190,yy=20+(i/4)*160;gm_route_arrow((H)&screen,x+54,yy+10,i+1);label((H)&screen,names[i],x,yy+66,160,30,18,rgb(151,204,226),1);}save(argv[1]);}
 puts("ALL PASS: no vehicle shadow; thin 2D/3D route; continuous left/right arrows; world-space destination projection, rotation and clipping");return 0;
}

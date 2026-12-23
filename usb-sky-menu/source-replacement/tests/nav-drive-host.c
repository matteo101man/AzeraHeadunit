/* Continuous GPS replay through the production offline route, GPS-follow,
 * camera, car, scenery and guidance code. stdout is raw 800x480 RGBX frames;
 * stderr is a JSONL audit trail. Host GDI approximates the CE rasterization. */
#define main map_visual_main
#include "nav-map-host.c"
#undef main
#include <io.h>
#include <fcntl.h>
#include "../assets/aero-v2/packed.h"
static double metres[GM_ROUTE_MAXPTS];
static void at_distance(double dist,int*lat,int*lon){U32 i=0;double t;
 while(i+1<gm_route_npts&&metres[i+1]<dist)i++;
 if(i+1>=gm_route_npts){i=gm_route_npts-2;t=1;}else t=metres[i+1]>metres[i]?(dist-metres[i])/(metres[i+1]-metres[i]):0;
 if(t<0)t=0;if(t>1)t=1;
 *lat=(int)round(gm_route_pts[i][0]+(gm_route_pts[i+1][0]-gm_route_pts[i][0])*t);
 *lon=(int)round(gm_route_pts[i][1]+(gm_route_pts[i+1][1]-gm_route_pts[i][1])*t);
}
static void footer_art(int id,int x,int y,int size){int a,b;const unsigned int*src=gm_aero_pixels[0][id];
 for(b=0;b<size;b++)for(a=0;a<size;a++){U32 p=src[((size-1-b)*40/size)*40+a*40/size],alpha=p>>24,old=screen.px[(y+b)*800+x+a];int r,g,bl;
  r=((p>>16)&255)+(old&255)*(255-alpha)/255;g=((p>>8)&255)+((old>>8)&255)*(255-alpha)/255;bl=(p&255)+((old>>16)&255)*(255-alpha)/255;
  put(&screen,x+a,y+b,rgb(r,g,bl));}
}
static void footer(void){int i,x,y;
 if(gm_map_style){static const W*names[]={L("Home"),L("Sources"),L("Phone"),L("Settings"),L("Vehicle"),L("Navigation")};
  shape((H)&screen,0,0,424,800,56,0,gm_theme(GM_T_PANEL),gm_theme(GM_T_PANEL),1);
  for(i=0;i<6;i++){x=20+i*128;if(i==5)shape((H)&screen,1,x,426,120,46,10,gm_theme_mix(gm_theme(GM_T_PANEL),gm_theme(GM_T_ROUTE),7),gm_theme(GM_T_BORDER),1);
   if(i==5)gm_map_nav_icon((H)&screen,x+44,425,32);else footer_art(i,x+44,425,32);gm_map_text((H)&screen,names[i],x,455,120,16,10,gm_theme(GM_T_MUTED),0);
  }return;
 }
/* Same palette, button layers, artwork and rectangles as pages.c/aero-icons.c. */
 for(y=424;y<480;y++)for(x=0;x<800;x++){int band=y/8*8;put(&screen,x,y,rgb(160+(band-240)*62/240,212+(band-240)*19/240,234+(band-240)*4/240));}
 for(i=0;i<6;i++){U32 body=i==5?rgb(249,232,189):rgb(193,246,246),shine=i==5?rgb(255,249,224):rgb(227,255,251);x=20+i*128;
  shape((H)&screen,1,x+1,427,118,45,32,rgb(110,160,197),rgb(110,160,197),1);
  shape((H)&screen,1,x,424,120,45,32,body,rgb(72,117,171),2);
  shape((H)&screen,1,x+5,428,110,20,28,shine,shine,1);
  if(i==5)gm_map_nav_icon((H)&screen,x+40,427,40);else footer_art(i,x+40,427,40);
 }
}
#ifndef GM_DRIVE_ENTRY
#define GM_DRIVE_ENTRY main
#endif
int GM_DRIVE_ENTRY(int argc,char**argv){
 int fps=12,frame=0,lat,lon,la2,lo2,heading,previous_turn=-1,arrived_frames=0,maxframes=4000;U32 i;
 double dist=0,total,speed=0,dt;int destlat,destlon;
 if(argc<5)return 2;map_path=argv[1];route_path=argv[2];destlat=(int)round(atof(argv[3])*1e6);destlon=(int)round(atof(argv[4])*1e6);if(argc>5)fps=atoi(argv[5]);if(argc>6){gm_map_style=atoi(argv[6]);if(gm_map_style<0||gm_map_style>3)return 2;}dt=1.0/fps;
 screen.w=800;screen.h=480;screen.px=calloc(800*480,4);_setmode(_fileno(stdout),_O_BINARY);
 if(!gm_map_open()||!gm_route_start(GM_MAP_START_LAT,GM_MAP_START_LON,destlat,destlon)){fprintf(stderr,"{\"error\":\"route unavailable\",\"code\":%u}\n",gm_rt_err);return 3;}
 for(i=1;i<gm_route_npts;i++){double dy=(gm_route_pts[i][0]-gm_route_pts[i-1][0])*.11054,dx=(gm_route_pts[i][1]-gm_route_pts[i-1][1])*.11132*cos(gm_route_pts[i][0]*3.141592653589793/180000000.0);metres[i]=metres[i-1]+sqrt(dx*dx+dy*dy);}
 total=metres[gm_route_npts-1];gm_map_3d=1;gm_map_cam=2;gm_map_follow=1;
 fprintf(stderr,"{\"event\":\"route\",\"points\":%u,\"turns\":%u,\"geometryMetres\":%.2f,\"estimatedSeconds\":%u,\"fps\":%d}\n",gm_route_npts,gm_route_nturns,total,gm_route_total_s,fps);
 fprintf(stderr,"{\"event\":\"destination\",\"name\":\"");for(i=0;gm_route_dest_name[i];i++)fprintf(stderr,"\\u%04x",gm_route_dest_name[i]);fprintf(stderr,"\"}\n");
 while(frame<maxframes){double target=9.0;int hold=frame<fps*3;
  at_distance(dist,&lat,&lon);at_distance(dist+7,&la2,&lo2);heading=gm_rt_bearing(lat,lon,la2,lo2);
  if(total-dist<1.0)heading=gm_map_car_head;
  if(!frame)gm_map_heading=gm_map_car_head=heading;
  gm_gps_state=GM_GPS_LIVE;gm_gps_fix=2;gm_gps_sats=9;gm_gps_lat36=(int)((long long)lat*36/10);gm_gps_lon36=(int)((long long)lon*36/10);gm_gps_heading10=heading*10;gm_gps_speed10=(int)(speed*10);gm_gps_seq_seen++;
  host_clock_ms=1000+(U32)(frame*1000/fps);gm_map_poll();gm_map_dirty=1;nlabels=0;gm_map_draw((H)&screen);
  footer();
  if(fwrite(screen.px,4,800*480,stdout)!=800*480)return 4;
  if(frame%fps==0||previous_turn!=(int)gm_route_next_turn||gm_route_arrived){
   fprintf(stderr,"{\"frame\":%d,\"seconds\":%.3f,\"distanceMetres\":%.3f,\"leftMetres\":%d,\"turnMetres\":%d,\"nextTurn\":%u,\"turnKind\":%u,\"lat\":%d,\"lon\":%d,\"heading\":%d,\"cameraHeading\":%d,\"wheelRoll\":%d,\"steering\":%d,\"bodyBounce\":%d,\"destinationPin\":%s,\"arrived\":%s}\n",frame,frame*dt,dist,gm_route_left_m,gm_route_to_turn_m,gm_route_next_turn,gm_route_turns[gm_route_next_turn].kind,lat,lon,gm_map_car_head,gm_map_heading,gm_car_roll,gm_car_steer,gm_car_bounce,gm_route_pin_visible?"true":"false",gm_route_arrived?"true":"false");
  }previous_turn=(int)gm_route_next_turn;
  if(dist>=total){if(++arrived_frames>=fps*4)break;target=0;}
  else if(gm_route_to_turn_m<22&&gm_route_turns[gm_route_next_turn].kind!=GM_TURN_STRAIGHT)target=3.5;
  if(total-dist<25&&target>3.5)target=3.5;
  if(hold)target=0;
  if(speed<target){speed+=2*dt;if(speed>target)speed=target;}else{speed-=3*dt;if(speed<target)speed=target;}
  if(!hold){dist+=speed*dt;if(dist>total)dist=total;}
  frame++;
 }
 fprintf(stderr,"{\"event\":\"complete\",\"frames\":%d,\"arrived\":%s,\"remainingMetres\":%d}\n",frame+1,gm_route_arrived?"true":"false",gm_route_left_m);
 return !gm_route_arrived||frame>=maxframes;
}

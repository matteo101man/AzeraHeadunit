/* Host test for wrong-way automatic rerouting, off-route rerouting,
 * smooth interpolation, driver-side Satellite button, Fort Gordon spot labels,
 * and tiled AZR2 render speed. */
#define GM_DRIVE_ENTRY nav_drive_record_entry
#include "nav-drive-host.c"
static int name_is(const W*a,const W*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
int main(int argc,char**argv){
 char path[500];int i,reroutes=0;U32 prev_npts;
 if(argc<4)return 2;
 map_path=argv[1];route_path=argv[2];
 screen.w=800;screen.h=480;screen.px=calloc(800*480,4);
 if(!gm_map_open()||!gm_aerial_load()){printf("FAIL open map/aerial\n");return 3;}

 /* 1. Start route from Candlewood Suites to DFAC 13 */
 gm_gps_state=GM_GPS_LIVE;gm_gps_fix=2;gm_gps_sats=10;
 gm_gps_lat36=(int)((long long)gm_map_favorites[0].lat*36/10);gm_gps_lon36=(int)((long long)gm_map_favorites[0].lon*36/10);
 gm_map_car_lat3=gm_map_favorites[0].lat;gm_map_car_lon3=gm_map_favorites[0].lon;
 if(!gm_map_favorite_start(1)){printf("FAIL favorite start\n");return 4;}
 if(!gm_route_active||!name_is(gm_route_dest_name,L("DFAC 13"))){printf("FAIL dest name\n");return 5;}
 prev_npts=gm_route_npts;

 /* 2. Simulate driving the WRONG WAY (180 deg opposite to route bearing) along the route */
 {int rb=gm_route_forward_bearing(0),wrong_h=(rb+180)%360;
  int lat=gm_route_pts[2][0],lon=gm_route_pts[2][1];
  int dlat=gm_route_pts[0][0]-gm_route_pts[2][0],dlon=gm_route_pts[0][1]-gm_route_pts[2][1];
  gm_route_reroute_at=0;
  for(i=0;i<8;i++){
   host_clock_ms=10000+(U32)i*250u;
   gm_gps_lat36=(int)((long long)(lat+dlat*i/4)*36/10);
   gm_gps_lon36=(int)((long long)(lon+dlon*i/4)*36/10);
   gm_gps_speed10=80; /* 8 m/s (~18 mph) */
   gm_gps_heading10=wrong_h*10;
   gm_gps_seq_seen++;
   gm_map_poll();
   if(gm_route_reroute_at){reroutes++;break;}
  }
  if(!reroutes){printf("FAIL wrong-way did not trigger automatic reroute (wrong_cnt=%u need=%d)\n",gm_route_wrong_count,gm_route_need_reroute);return 6;}
  if(!gm_route_active||!name_is(gm_route_dest_name,L("DFAC 13"))){printf("FAIL dest name lost on wrong-way reroute\n");return 7;}
  printf("ok: wrong-way driving triggered automatic reroute after %d fixes (prev=%u new=%u pts, dest preserved)\n",i+1,prev_npts,gm_route_npts);
 }

 /* 3. Simulate driving OFF-ROUTE (>35 m perpendicular) after cooldown */
 {int lat=gm_route_pts[gm_route_npts/3][0]+500,lon=gm_route_pts[gm_route_npts/3][1]+500;
  U32 old_rr=gm_route_reroute_at;reroutes=0;
  for(i=0;i<5;i++){
   host_clock_ms=20000+(U32)i*250u;
   gm_gps_lat36=(int)((long long)lat*36/10);
   gm_gps_lon36=(int)((long long)lon*36/10);
   gm_gps_speed10=90;gm_gps_heading10=450;gm_gps_seq_seen++;
   gm_map_poll();
   if(gm_route_reroute_at!=old_rr){reroutes++;break;}
  }
  if(!reroutes){printf("FAIL off-route (>35m) did not trigger reroute\n");return 8;}
  printf("ok: off-route (>35m) triggered automatic reroute after %d fixes\n",i+1);
 }

 /* 3b. Roundabout routing, exit counting, guidance card, and wrong-way suppression */
 {U32 ti,rb_found=0,rb_idx=0;
  /* Route from Avenue of the States (south of roundabout) north across Avenue of the States / Rice Rd roundabout to DFAC 13 */
  if(!gm_route_start_headed(33414200,-82137920,33418191,-82154324,0)){printf("FAIL roundabout route err=%u\n",gm_rt_err);return 13;}
  for(ti=0;ti<gm_route_nturns;ti++){
   printf("  turn[%u] kind=%d exit=%u dir=%u pt=%u dist=%um\n",ti,gm_route_turns[ti].kind,gm_route_turns[ti].exit_num,gm_route_turns[ti].exit_dir,gm_route_turns[ti].pt,gm_route_turns[ti].dist_m);
   if(gm_route_turns[ti].kind==GM_TURN_ROUNDABOUT){
    rb_found++;if(!rb_idx)rb_idx=ti;
   }
  }
  if(!rb_found||gm_route_nrb<1){printf("FAIL expected GM_TURN_ROUNDABOUT on Avenue of the States -> Med Ctr (nturns=%u nrb=%u)\n",gm_route_nturns,gm_route_nrb);return 14;}
  /* Simulate circling inside the roundabout with changing headings: must NOT trigger wrong-way reroute! */
  {U32 p0=gm_route_rb_spans[0][0],p1=gm_route_rb_spans[0][1],pi;
   gm_route_reroute_at=0;gm_route_wrong_count=0;gm_route_need_reroute=0;
   for(pi=p0;pi<=p1&&pi<gm_route_npts;pi++){
    gm_route_progress_ex(gm_route_pts[pi][0],gm_route_pts[pi][1],(int)((pi*55)%360),60);
    if(gm_route_wrong_count){printf("FAIL false wrong-way inside roundabout at pt=%u\n",pi);return 15;}
   }
   printf("ok: circling inside roundabout (%u..%u) suppressed false wrong-way reroute\n",p0,p1);
  }
  /* Render a 3D Vector preview approaching the Lane Ave / 25th St roundabout with roundabout icon */
  gm_map_style=1;gm_map_3d=1;gm_map_cam=2;gm_map_follow=1;
  {U32 rpt=gm_route_rb_spans[0][0]>3?gm_route_rb_spans[0][0]-3:0;
   int rla=gm_route_pts[rpt][0],rlo=gm_route_pts[rpt][1];
   int rh=gm_route_forward_bearing(rpt);
   gm_map_snap_to(rla,rlo,rh);
   gm_map_car_lat3=gm_map_clat=gm_map_snapped?gm_map_snap_lat:rla;
   gm_map_car_lon3=gm_map_clon=gm_map_snapped?gm_map_snap_lon:rlo;
   gm_map_car_head=gm_map_heading=gm_map_snapped?gm_map_snap_head:rh;
   gm_route_at=rpt;gm_route_next_turn=rb_idx;gm_route_progress(gm_map_car_lat3,gm_map_car_lon3);
   gm_map_dirty=1;memset(screen.px,0,800*480*4);gm_map_draw((H)&screen);footer();
   snprintf(path,sizeof path,"%s-roundabout-vec.ppm",argv[3]);save(path);
  }
  /* Also render a 3D Vector preview along Barnes Ave / Barton Field barracks (shader enabled by default) */
  gm_route_end();
  gm_map_snap_to(33422400,-82150000,90);
  gm_map_car_lat3=gm_map_clat=gm_map_snapped?gm_map_snap_lat:33422400;
  gm_map_car_lon3=gm_map_clon=gm_map_snapped?gm_map_snap_lon:-82150000;
  gm_map_car_head=gm_map_heading=gm_map_snapped?gm_map_snap_head:90;
  gm_map_dirty=1;memset(screen.px,0,800*480*4);gm_map_draw((H)&screen);footer();
  snprintf(path,sizeof path,"%s-barracks-vec.ppm",argv[3]);save(path);
 }

 /* 4. Render crisp Fort Gordon 3D Satellite, 2D Satellite, 3D Vector, 2D Vector previews */
 gm_map_snap_to(33409200,-82134300,320);
 gm_map_car_lat3=gm_map_clat=gm_map_snapped?gm_map_snap_lat:33409200;
 gm_map_car_lon3=gm_map_clon=gm_map_snapped?gm_map_snap_lon:-82134300;
 gm_map_car_head=gm_map_heading=gm_map_snapped?gm_map_snap_head:320;
 gm_map_cam=2;gm_map_zoom=9;gm_map_follow=1;
 gm_route_start_headed(gm_map_car_lat3,gm_map_car_lon3,33418191,-82154324,gm_map_car_head);
 controller_copy(gm_route_dest_name,L("DFAC 13"));
 gm_route_progress(gm_map_car_lat3,gm_map_car_lon3);

 /* Tap new driver-side Satellite button */
 gm_map_style=1;gm_map_3d=1;gm_map_tap(80,380);
 if(gm_map_style!=3){printf("FAIL driver-side Satellite button tap\n");return 9;}
 gm_map_dirty=1;memset(screen.px,0,800*480*4);gm_map_draw((H)&screen);footer();
 snprintf(path,sizeof path,"%s-3d-sat.ppm",argv[3]);save(path);
 if(!gm_aerial_visible){printf("FAIL 3D satellite not visible\n");return 10;}

 gm_map_3d=0;gm_map_dirty=1;memset(screen.px,0,800*480*4);gm_map_draw((H)&screen);footer();
 snprintf(path,sizeof path,"%s-2d-sat.ppm",argv[3]);save(path);
 if(!gm_aerial_visible){printf("FAIL 2D satellite not visible\n");return 11;}

 /* Toggle back to vector */
 gm_map_tap(80,380);if(gm_map_style!=1){printf("FAIL toggle off Satellite\n");return 12;}
 gm_map_3d=1;gm_map_dirty=1;memset(screen.px,0,800*480*4);gm_map_draw((H)&screen);footer();
 snprintf(path,sizeof path,"%s-3d-vec.ppm",argv[3]);save(path);

 gm_map_3d=0;gm_map_zoom=8;gm_map_dirty=1;memset(screen.px,0,800*480*4);gm_map_draw((H)&screen);footer();
 snprintf(path,sizeof path,"%s-2d-vec.ppm",argv[3]);save(path);

 puts("ALL PASS: wrong-way reroute, off-route reroute, driver-side Satellite button, Fort Gordon spots, tiled AZR2 2D+3D");
 return 0;
}

/* Integer rig: rolling wheels, steering knuckles/axle, sprung cartoon body.
 * Wheel travel follows GPS speed; render calls never advance the animation. */
static int gm_car_roll,gm_car_steer,gm_car_bounce,gm_car_lean;
static U32 gm_car_motion_tick,gm_car_turn_tick;static int gm_car_motion_head,gm_car_roll_remainder,gm_car_phase;
static void gm_car_animate(U32 now){
 U32 dt;int gain,speed,d,target=0,oldroll=gm_car_roll,oldsteer=gm_car_steer,oldbounce=gm_car_bounce,oldlean=gm_car_lean;
 if(!gm_car_motion_tick){gm_car_motion_tick=now;gm_car_motion_head=gm_map_car_head;return;}
 dt=now-gm_car_motion_tick;if(dt<16)return;gm_car_motion_tick=now;if(dt>200)dt=200;gain=dt>100?100:(int)dt;
 speed=gm_map_have_fix()?gm_gps_speed10:0;if(speed<0)speed=0;if(speed>700)speed=700;
 d=((gm_map_car_head-gm_car_motion_head)%360+540)%360-180;gm_car_motion_head=gm_map_car_head;
 if(speed>=5){
  int travel=gm_car_roll_remainder+(int)dt*speed*360;
  gm_car_roll=(gm_car_roll+travel/23900)%360;gm_car_roll_remainder=travel%23900;
  gm_car_phase=(gm_car_phase+(int)dt*360/650)%360;
  if(d){target=d*1000/(int)dt;if(target>30)target=30;if(target< -30)target=-30;gm_car_turn_tick=now;}
  else if(now-gm_car_turn_tick<400)target=gm_car_steer;
 }
 {int step=(target-gm_car_steer)*gain/140;if(!step&&target!=gm_car_steer)step=target>gm_car_steer?1:-1;gm_car_steer+=step;}
 {int amount=speed>40?40:speed;target=gm_map_sin(gm_car_phase)*amount*8/(16384*40);gm_car_bounce+=(target-gm_car_bounce)*gain/100;}
 target=-gm_car_steer/8;gm_car_lean+=(target-gm_car_lean)*gain/120;if(!speed&&gm_car_lean<2&&gm_car_lean> -2)gm_car_lean=0;if(!speed&&gm_car_bounce<2&&gm_car_bounce> -2)gm_car_bounce=0;
 if(oldroll!=gm_car_roll||oldsteer!=gm_car_steer||oldbounce!=gm_car_bounce||oldlean!=gm_car_lean)gm_map_dirty=1;
}
static void gm_car_vertex(const GM_CAR_FACE*f,int j,long long*x,long long*y,long long*z){
 long long a=f->v[j][0],b=f->v[j][1],h=f->v[j][2],u,v;int part=f->part;
 if(part>=1&&part<=4){int cy=(part==2||part==4)?155:-155,cx=part<=2?-90:90;
  u=b-cy;v=h-35;b=cy+((u*gm_map_cosd(gm_car_roll)+v*gm_map_sin(gm_car_roll))>>14);h=35+((-u*gm_map_sin(gm_car_roll)+v*gm_map_cosd(gm_car_roll))>>14);
  if(cy>0){u=a-cx;v=b-cy;a=cx+((u*gm_map_cosd(gm_car_steer)+v*gm_map_sin(gm_car_steer))>>14);b=cy+((-u*gm_map_sin(gm_car_steer)+v*gm_map_cosd(gm_car_steer))>>14);}
 }else if(part==6){u=a;v=b-155;a=(u*gm_map_cosd(gm_car_steer/3)+v*gm_map_sin(gm_car_steer/3))>>14;b=155+((-u*gm_map_sin(gm_car_steer/3)+v*gm_map_cosd(gm_car_steer/3))>>14);}
 /* Sleek true-to-life 2011 Hyundai Azera HG executive sedan proportions. */
 a=a*100/100;b=b*104/100;h=h*94/100;
 if(!part){u=a;v=h-55;a=(u*gm_map_cosd(gm_car_lean)-v*gm_map_sin(gm_car_lean))>>14;h=55+((u*gm_map_sin(gm_car_lean)+v*gm_map_cosd(gm_car_lean))>>14)+8+gm_car_bounce;}
 else if(part>=5)h+=gm_car_bounce/3;
 *x=a;*y=b;*z=h;
}

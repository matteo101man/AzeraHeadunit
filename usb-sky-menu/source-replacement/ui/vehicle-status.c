/* Observation-only page: never switches camera, display or audio. */
static U32 gm_vehicle_reverse_view,gm_vehicle_illumination_view;
static U32 gm_vehicle_age=0xffffffffu,gm_vehicle_transport;
static int gm_vehicle_keep_state(void){
#ifdef AZERA_STANDALONE
 return gm_car_mode();
#else
 return 0;
#endif
}
/* view: 0 unknown,1 off,2 on,3 stale,4 connection unavailable,5 invalid */
static U32 gm_vehicle_status_view(const GM_SNAPSHOT*s,U32 bit,int value,U32 now){
 U32 age=now-s->system_at;
 if(gm_transport_view!=GM_TRANSPORT_ATTACHED)return 4;
 if(value!=0&&value!=1)return (s->valid&bit)?5:0;
 if(!(s->valid&bit))return 0;
 if(!gm_vehicle_keep_state()&&age>3000)return 3;
 return value?2:1;
}
static const W*gm_vehicle_status_value(U32 view){
 return view==1?L("Off"):view==2?L("On"):view==3?L("Stale / unavailable"):
  view==4?L("Connection unavailable"):view==5?L("Invalid / unavailable"):L("Unavailable");
}
static void gm_vehicle_status_draw(H dc){
 const GM_SNAPSHOT*s=&gm_ui_snapshot;U32 now=GetTickCount();W text[100],*out;
 gm_vehicle_transport=gm_transport_view;
 gm_vehicle_reverse_view=gm_vehicle_status_view(s,GM_VALID_REVERSE,s->reverse,now);
 gm_vehicle_illumination_view=gm_vehicle_status_view(s,GM_VALID_ILLUMINATION,s->illumination,now);
 gm_vehicle_age=(s->reverse==0||s->reverse==1||s->illumination==0||s->illumination==1)?now-s->system_at:0xffffffffu;
 shape(dc,1,30,74,730,84,20,rgb(227,255,251),rgb(72,117,171),1);
 label(dc,L("Reverse signal"),46,80,310,32,22,rgb(29,61,99),0);
 gm_status_label(dc,gm_vehicle_status_value(gm_vehicle_reverse_view),360,80,384,64,22,rgb(29,61,99),0);
 shape(dc,1,30,182,730,84,20,rgb(227,255,251),rgb(72,117,171),1);
 label(dc,L("Illumination signal"),46,188,310,32,22,rgb(29,61,99),0);
 gm_status_label(dc,gm_vehicle_status_value(gm_vehicle_illumination_view),360,188,384,64,22,rgb(29,61,99),0);
 if(gm_vehicle_transport==GM_TRANSPORT_DISABLED)controller_copy(text,L("Vehicle connection disabled."));
 else if(gm_vehicle_transport==GM_TRANSPORT_STARTING)controller_copy(text,L("Waiting for the vehicle connection."));
 else if(gm_vehicle_transport!=GM_TRANSPORT_ATTACHED)controller_copy(text,L("Vehicle connection unavailable."));
 else if(gm_vehicle_reverse_view==3||gm_vehicle_illumination_view==3)controller_copy(text,L("No recent vehicle update. Waiting for fresh information."));
 else if(gm_vehicle_reverse_view==0&&gm_vehicle_illumination_view==0)controller_copy(text,L("Connected. Waiting for vehicle information."));
 else if(gm_vehicle_reverse_view==5||gm_vehicle_illumination_view==5)controller_copy(text,L("Vehicle information could not be verified."));
 else if(gm_vehicle_keep_state()&&gm_vehicle_age>3000u)controller_copy(text,L("Connected. Live car signals active."));
 else{
  out=controller_copy(text,L("Last vehicle update: "));
  out=controller_number(out,(int)(gm_vehicle_age/1000));controller_copy(out,L(" seconds ago."));
 }
 gm_status_label(dc,text,30,296,730,50,18,rgb(29,61,99),0);
 label(dc,L("Reverse signal does not provide a camera image."),30,362,730,32,18,rgb(29,61,99),0);
}
static int gm_vehicle_status_tap(int x,int y){(void)x;(void)y;return 0;}

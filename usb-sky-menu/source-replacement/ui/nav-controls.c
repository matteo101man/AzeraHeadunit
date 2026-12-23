#include "nav-art.c"
static void gm_map_nav_icon(H dc,int x,int y,int size){gm_map_art(dc,GM_NAV_ART_MAP,x,y,gm_map_style?32:size>=36?40:32);}
static void gm_map_button(H dc,int x,int y,int kind,const W*caption,int selected){
 U32 edge=rgb(72,117,171),body=selected?rgb(249,232,189):rgb(185,241,241);
 gm_key_target(x,y,60,56,1);
 if(gm_map_style){int art=kind==0?GM_NAV_ART_IN:kind==1?GM_NAV_ART_OUT:kind==2?GM_NAV_ART_CENTER:kind==4?GM_NAV_ART_END:kind==5?GM_NAV_ART_GO:caption[0]=='2'?GM_NAV_ART_2D:GM_NAV_ART_3D;
  U32 fill=selected?gm_theme_mix(gm_theme(GM_T_PANEL),gm_theme(GM_T_ROUTE),8):gm_theme(GM_T_PANEL);
  shape(dc,1,x+8,y+6,44,44,12,fill,gm_theme(GM_T_BORDER),1);gm_map_art(dc,art,x+14,y+12,32);return;}

 shape(dc,1,x+1,y+3,60,53,16,rgb(160,184,187),rgb(160,184,187),1);
 shape(dc,1,x,y,60,54,28,body,edge,2);
 shape(dc,1,x+4,y+3,52,20,12,selected?rgb(255,249,224):rgb(222,255,251),selected?rgb(255,249,224):rgb(222,255,251),1);
 {int art=kind==0?GM_NAV_ART_IN:kind==1?GM_NAV_ART_OUT:kind==2?GM_NAV_ART_CENTER:kind==4?GM_NAV_ART_END:kind==5?GM_NAV_ART_GO:caption[0]=='2'?GM_NAV_ART_2D:GM_NAV_ART_3D;
  gm_map_art(dc,art,x+14,y+1,32);}
 label(dc,kind<0?L("View"):caption,x,y+33,60,17,11,rgb(29,61,99),1);
}

/* A real layer toggle, independent of 2D/3D and of an active route. */
static void gm_map_layer_toggle(void){
 if(gm_map_style==3){gm_map_style=1;gm_aerial_visible=0;}
 else {if(!gm_aerial_load()){controller_status=L("Imagery cache not found in Maps.");return;}gm_map_style=3;}
 gm_map_dirty=1;gm_ui_sound(GM_SFX_SELECT);
}
/* Generous driver-side (bottom-left) Satellite toggle, well clear of bezel & footer. */
#define GM_SAT_X 16
#define GM_SAT_Y 354
#define GM_SAT_W 128
#define GM_SAT_H 52
static int gm_map_layer_hit(int x,int y){return x>=GM_SAT_X-6&&x<GM_SAT_X+GM_SAT_W+8&&y>=GM_SAT_Y-8&&y<GM_SAT_Y+GM_SAT_H+8;}
static void gm_map_layer_button(H dc){int on=gm_map_style==3;
 gm_key_target(GM_SAT_X,GM_SAT_Y,GM_SAT_W,GM_SAT_H,1);
 shape(dc,1,GM_SAT_X,GM_SAT_Y,GM_SAT_W,GM_SAT_H,14,on?gm_theme(GM_T_ROUTE):gm_theme(GM_T_PANEL),on?GM_MAP_RGB(255,255,255):gm_theme(GM_T_BORDER),2);
 label(dc,on?L("Satellite: ON"):L("Satellite"),GM_SAT_X+6,GM_SAT_Y,GM_SAT_W-12,GM_SAT_H,15,on?GM_MAP_RGB(255,255,255):gm_theme(GM_T_INK),1);
}
/* Live GPS MPH speedometer badge beside the driver-side Satellite button (y=354, h=52). */
#define GM_SPD_X 154
#define GM_SPD_Y 354
#define GM_SPD_W 88
#define GM_SPD_H 52
static int gm_map_speed_mph(void){int mph;
 if(!gm_map_have_fix())return -1;
 if(gm_gps_speed10<5)return 0;   /* suppress <1 mph stationary GPS jitter */
 mph=(gm_gps_speed10*224+500)/1000;
 return mph>199?199:mph;}
static void gm_map_speed_draw(H dc){int mph=gm_map_speed_mph();W num[12];
 shape(dc,1,GM_SPD_X,GM_SPD_Y,GM_SPD_W,GM_SPD_H,14,gm_theme(GM_T_PANEL),gm_theme(GM_T_BORDER),2);
 if(mph<0)controller_copy(num,L("--"));else controller_number(num,mph);
 label(dc,num,GM_SPD_X+4,GM_SPD_Y+2,GM_SPD_W-8,30,25,gm_theme(GM_T_INK),1);
 label(dc,L("MPH"),GM_SPD_X+4,GM_SPD_Y+32,GM_SPD_W-8,16,11,gm_theme(GM_T_MUTED),1);
}
/* Clean frameless live 24-hour local clock tucked in the true bottom-right corner (below rail, above footer). */
#define GM_CLK_X 704
#define GM_CLK_Y 384
#define GM_CLK_W 88
#define GM_CLK_H 32
static int gm_map_clock_key(void){
#ifdef GM_MAP_HOST
 return 20*60+22;
#else
 GM_CLOCK_TIME t;GetLocalTime(&t);
 if(!gm_clock_valid(&t))return -1;
 return t.hour*60+t.minute;
#endif
}
static void gm_map_clock_draw(H dc){
 W txt[12],*o=txt;U32 fg,halo;
#ifdef GM_MAP_HOST
 int hr=20,mn=22;
#else
 GM_CLOCK_TIME t;int hr=-1,mn=0;
 GetLocalTime(&t);if(gm_clock_valid(&t)){hr=t.hour;mn=t.minute;}
#endif
 if(hr<0){controller_copy(txt,L("--:--"));}
 else{
  if(hr<10)*o++='0';
  o=controller_number(o,hr);*o++=':';
  if(mn<10)*o++='0';
  controller_number(o,mn);
 }
 if(gm_aerial_visible||gm_map_style==2){fg=GM_MAP_RGB(250,253,255);halo=GM_MAP_RGB(16,24,32);}
 else{fg=gm_theme(GM_T_INK);halo=GM_MAP_RGB(248,251,250);}
 label(dc,txt,GM_CLK_X-1,GM_CLK_Y,GM_CLK_W,GM_CLK_H,21,halo,1);
 label(dc,txt,GM_CLK_X+1,GM_CLK_Y,GM_CLK_W,GM_CLK_H,21,halo,1);
 label(dc,txt,GM_CLK_X,GM_CLK_Y-1,GM_CLK_W,GM_CLK_H,21,halo,1);
 label(dc,txt,GM_CLK_X,GM_CLK_Y+1,GM_CLK_W,GM_CLK_H,21,halo,1);
 label(dc,txt,GM_CLK_X,GM_CLK_Y,GM_CLK_W,GM_CLK_H,21,fg,1);
}

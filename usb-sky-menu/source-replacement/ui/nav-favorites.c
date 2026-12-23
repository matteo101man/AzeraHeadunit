/* Permanent offline quick destinations; use the live GPS fix as the origin. */
typedef struct{const W*name;const W*address;int lat,lon;}GM_MAP_FAVORITE;
static const GM_MAP_FAVORITE gm_map_favorites[]={
 {L("Candlewood Suites"),L("Building 38300, 215 Ave of the States, Fort Gordon, GA 30905"),33409953,-82133808},
 {L("DFAC 13"),L("24413 Brainard Ave, Augusta, GA 30905"),33418191,-82154324},
 {L("Fisher Hall"),L("29816 Chamberlain Ave, Fort Gordon, GA 30905"),33426162,-82139270},
 {L("Student Parking 1"),L("Barnes Ave, Barton Field, Fort Gordon, GA 30905"),33422457,-82149427}
};
#define GM_FAVORITES_COUNT ((int)(sizeof gm_map_favorites/sizeof gm_map_favorites[0]))
static W gm_favorites_note[96];
static int gm_map_favorite_start(int id){const GM_MAP_FAVORITE*f;int lat,lon;
 if(id<0||id>=GM_FAVORITES_COUNT)return 0;f=&gm_map_favorites[id];
 if(!gm_map_have_fix()){controller_copy(gm_favorites_note,L("Waiting for a GPS fix to navigate."));return 0;}
 lat=gm_map_car_lat3?gm_map_car_lat3:gm_map_car_lat();lon=gm_map_car_lon3?gm_map_car_lon3:gm_map_car_lon();
 if(!gm_route_start_headed(lat,lon,f->lat,f->lon,gm_gps_speed10>=12?gm_map_car_head:-1)){controller_copy(gm_favorites_note,L("Could not find a route. Check the local route file."));return 0;}
 controller_copy(gm_route_dest_name,f->name);gm_favorites_open=0;gm_favorites_note[0]=0;gm_map_follow=1;gm_map_3d=1;gm_map_dirty=1;controller_status=L("Route ready.");return 1;
}
static int gm_map_favorites_tap(int x,int y){int id;
 if(x>=624&&x<784&&y>=8&&y<52){gm_favorites_open=!gm_favorites_open;gm_favorites_note[0]=0;gm_ui_sound(GM_SFX_SELECT);return 1;}
 if(!gm_favorites_open)return 0;
 if(x>=636&&x<706&&y>=62&&y<102){gm_favorites_open=0;return 1;}
 if(x>=48&&x<690&&y>=104&&y<104+GM_FAVORITES_COUNT*68){id=(y-104)/68;gm_map_favorite_start(id);gm_ui_sound(GM_SFX_SELECT);}return 1;
}
static void gm_map_favorites_draw(H dc){int i;
 gm_key_target(624,8,160,44,1);shape(dc,1,624,8,160,44,12,gm_theme(GM_T_PANEL),gm_theme(GM_T_BORDER),1);
 label(dc,L("Favorites"),632,8,144,44,18,gm_theme(GM_T_INK),0);
 if(!gm_favorites_open)return;
 shape(dc,1,30,58,680,350,16,gm_theme(GM_T_PANEL),gm_theme(GM_T_BORDER),1);
 label(dc,L("Saved places"),48,64,450,34,21,gm_theme(GM_T_INK),0);label(dc,L("Close"),638,64,64,34,14,gm_theme(GM_T_MUTED),0);
 for(i=0;i<GM_FAVORITES_COUNT;i++){int y=104+i*68;const GM_MAP_FAVORITE*f=&gm_map_favorites[i];
  gm_key_target(48,y,642,62,1);shape(dc,1,48,y,642,62,12,gm_theme_mix(gm_theme(GM_T_PANEL),gm_theme(GM_T_ROUTE),4),gm_theme(GM_T_BORDER),1);
  label(dc,f->name,60,y+2,560,30,19,gm_theme(GM_T_INK),0);label(dc,f->address,60,y+32,560,26,13,gm_theme(GM_T_MUTED),0);
  gm_map_art(dc,GM_NAV_ART_GO,644,y+15,32);
 }
 label(dc,gm_favorites_note[0]?gm_favorites_note:L("Choose a place to navigate from your current position."),48,378,642,26,13,gm_theme(GM_T_MUTED),0);
}

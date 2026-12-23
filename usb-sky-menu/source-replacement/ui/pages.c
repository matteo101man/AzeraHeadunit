#include "touch-layout.h"
static int gm_radio_listview_get(void);static int gm_radio_listview_set(int on);   /* ui/radio-globe.c (2.0.17) */
#include "keyboard-policy.h"
#include "aero-icons.c"
#include "action-icons.c"
static int gm_page; /* 0 retains the original sky/K.K. scene */
#include "clock-format.c"
#include "clock.c"
#include "boot-health.c"
#include "rear-camera.c"
#include "gps-feed.c"      /* 2.0.20: car position from DrFish (read only) */
#include "system-info.c"
static int gm_lyrics_select(const W*);
static int gm_music_is_audio(const W*);static void gm_music_play(const W*);
#include "storage.c"
#include "clear-logs.c"      /* Settings > System information > Clear logs (needs storage.c's find type) */
#include "file-explorer.c"
#include "time-zone.c"
#include "brightness.c"
#include "phone-files.c"
#include "wifi.c"
#include "sound.c"
#include "microphone.c"
#include "carplay.c"
#include "iphone.c"
#include "car-source.c"
static void gm_bt_devices_open(int from);   /* scene.c: Bluetooth devices page (Sources > Bluetooth, home Bluetooth tile) */
#include "fm-stations.c"   /* Offline Augusta, GA FM station directory, genres & 48x48 icons */
#include "toast.c"
#include "clock-keep.c"   /* 1.9.4: start-up clock floor, clock.txt, iPhone time */
#include "music-player.c"
#include "karaoke.c"
#include "usb-music.c"   /* 1.9.6: home USB source = the stick's Music folder, with lyrics */
#include "lyrics.c"
#include "diagnostics.c"
static void gm_dimmer_control_disable(void);
#include "brightness-preference.c"
#include "dimmer-control.c"
#include "vehicle-status.c"
#include "radio-presets.c"
#include "radio-controls.c"
#include "cloud-weather.c"   /* home weather box (GET /weather) */
#include "cloud-voice.c"     /* hold K.K.: voice assistant (POST /voice) */
#include "cloud.c"           /* internet features through the ESP32 bridge (cloud/API.md) */
#include "cloud-pages.c"     /* Sources > Net radio (globe), ChatGPT */
#include "decades-radio.c"   /* Sources > Decades: offline 70s-90s USB radio with live continuous dial (page 32) */
#include "live-captions.c"   /* Live Captions (CC): AzeraSTT.exe loading \DiskB\Models\azera-stt-int8.bin */
#include "inflate.c"         /* 2.0.21: zlib decoder for map tiles */
#include "nav-map.c"         /* Dedicated navigation tab; offline maps and vehicle GPS (page 31). */
static const W*gm_page_titles[]={L("Home"),L("Sources"),L("Phone"),L("Settings"),L("Vehicle"),L("Clock / date"),L("System information"),L("Time zone / DST"),L("Clock format"),L("Display brightness"),L("Saved brightness"),L("Display dimming"),L("Radio presets"),L("USB / SSD files"),L("File transfers"),L("Wi-Fi"),L("Wi-Fi password"),L("Radio controls"),L("Sound"),L("Microphone"),L("CarPlay"),L("Lyrics"),L("iPhone screen"),L("Files"),L("Car source"),L("Now playing"),L("Karaoke"),L("Karaoke"),L("Search songs"),L("Internet radio"),L("ChatGPT"),L("Map"),L("Decades")};
/* Visible Sources tiles, mapped to the original source indices so each keeps its
 * behaviour (1 FM, 3 USB, 4 CD, 6 AUX, 7 Bluetooth). AM, Satellite and iPod removed. */
static const W*gm_sources[]={L("FM / HD"),L("USB"),L("CD"),L("AUX"),L("Bluetooth"),L("Karaoke"),L("Internet radio"),L("ChatGPT"),L("Decades")};
static const int gm_source_map[]={1,3,4,6,7};
static const W*gm_settings[]={L("Sound / amplifier"),L("Clock / date"),L("Display / dimmer"),L("Voice commands"),L("System information"),L("Wi-Fi"),L("Files"),L("Radio view")};
static const W*gm_phone[]={L("Saved contacts"),L("Call controls"),L("Files"),L("CarPlay"),L("iPhone screen")};
/* The bottom bar only changes with the selected page (and during a tap bounce),
 * so it is drawn live once per page and then copied from a cache: drawing its
 * rounded buttons and alpha-blended icons every frame cost ~80 ms in the emulator. */
static CACHE gm_nav_cache;static int gm_nav_key=-1;
static void gm_draw_navigation(H dc){int i,key=gm_page*2+(bt_menu_open?1:0)+(gm_page==31?gm_map_style*100:0);
 int bouncing=tap_active&&tap_y>=GM_NAV_TOP&&(U32)(GetTickCount()-tap_started)<320;
 if(!bouncing&&gm_nav_cache.dc&&gm_nav_key==key){
  for(i=0;i<GM_NAV_COUNT;i++)gm_key_target(GM_NAV_LEFT+i*GM_NAV_STEP,GM_NAV_TOP,GM_NAV_WIDTH,GM_NAV_HEIGHT,1);
  BitBlt(dc,0,GM_NAV_TOP,800,480-GM_NAV_TOP,gm_nav_cache.dc,0,0,0x00cc0020);
 }else{
  if(gm_page==31&&gm_map_style)shape(dc,0,0,GM_NAV_TOP,800,480-GM_NAV_TOP,0,gm_theme(GM_T_PANEL),gm_theme(GM_T_PANEL),1);
  for(i=0;i<GM_NAV_COUNT;i++){int x=GM_NAV_LEFT+i*GM_NAV_STEP;
   if(gm_page==31&&gm_map_style){static const W*names[]={L("Home"),L("Sources"),L("Phone"),L("Settings"),L("Vehicle"),L("Navigation")};gm_key_target(x,GM_NAV_TOP,GM_NAV_WIDTH,GM_NAV_HEIGHT,1);
    if(i==5)shape(dc,1,x,GM_NAV_TOP+2,GM_NAV_WIDTH,46,10,gm_theme_mix(gm_theme(GM_T_PANEL),gm_theme(GM_T_ROUTE),7),gm_theme(GM_T_BORDER),1);
    if(i==5)gm_map_nav_icon(dc,x+(GM_NAV_WIDTH-32)/2,GM_NAV_TOP+1,32);else gm_aero_icon(dc,i,x+(GM_NAV_WIDTH-32)/2,GM_NAV_TOP+1,32);
    gm_map_text(dc,names[i],x,GM_NAV_TOP+31,GM_NAV_WIDTH,16,10,gm_theme(GM_T_MUTED),0);continue;}

   gm_puffy_button(dc,x,GM_NAV_TOP,GM_NAV_WIDTH,GM_NAV_HEIGHT,1,gm_page==(i==5?31:i));
   if(i==5)gm_map_nav_icon(dc,x+(GM_NAV_WIDTH-40)/2,GM_NAV_TOP+3,40);
   else gm_aero_icon(dc,i,x+(GM_NAV_WIDTH-40)/2,GM_NAV_TOP+3+gm_aero_bounce(x,GM_NAV_TOP,GM_NAV_WIDTH,GM_NAV_HEIGHT),40);
  }
  if(!bouncing&&(gm_nav_cache.dc||cache_create(&gm_nav_cache,dc,800,480-GM_NAV_TOP))){BitBlt(gm_nav_cache.dc,0,0,800,480-GM_NAV_TOP,dc,0,GM_NAV_TOP,0x00cc0020);gm_nav_key=key;}
 }
 gm_status_modal_draw(dc);
}
static const W*gm_source_subtitle(int i){GM_RADIO_VIEW v;
 if(gm_page==3&&i==0)return L("Open volume and mute");
 if(gm_page==1&&i<5&&gm_source_map[i]==3)return L("Play music from USB");
 if(gm_page==1&&i<5&&gm_source_map[i]<2)return L("Open radio controls");
 if(gm_page==1&&i<5&&gm_source_map[i]==4)return L("Switch the car to CD");
 if(gm_page==1&&i<5&&gm_source_map[i]==6)return L("Switch the car to AUX");
 if(gm_page==1&&i<5&&gm_source_map[i]==7)return L("Bluetooth audio");
 return L("Unavailable");
}
static int gm_draw_page(H dc){int i;const W**items=0;int count=0;
 gm_status_present=0;
 if(gm_page==22&&gm_iphone_fullscreen()){gm_iphone_fullscreen_draw(dc);return 1;}
 if(!gm_page){gm_draw_navigation(dc);return 0;}
 bluetooth_menu_background(dc);if(!((gm_page==17||gm_page==32)&&gm_stt_enabled))label(dc,gm_page_titles[gm_page],30,18,730,38,26,rgb(29,61,99),0);
 if(gm_page==17){gm_tuner_draw(dc);gm_stt_draw_header(dc,L("FM Radio"));gm_draw_navigation(dc);return 1;}
 if(gm_page==18){gm_sound_page_draw(dc);gm_draw_navigation(dc);return 1;}
 if(gm_page==19){gm_microphone_draw(dc);gm_draw_navigation(dc);return 1;}
 if(gm_page==20){gm_carplay_draw(dc);gm_draw_navigation(dc);return 1;}
 if(gm_page==21){gm_lyrics_draw(dc);gm_draw_navigation(dc);return 1;}
 if(gm_page==22){gm_iphone_draw(dc);gm_draw_navigation(dc);return 1;}
 if(gm_page==14){gm_files_draw(dc);gm_draw_navigation(dc);return 1;}
 if(gm_page==23){gm_fx_draw(dc);gm_draw_navigation(dc);return 1;}
 if(gm_page==24){gm_cs_draw(dc);gm_draw_navigation(dc);return 1;}
 if(gm_page==25){gm_music_draw(dc);gm_draw_navigation(dc);return 1;}
 if(gm_page==26){gm_karaoke_draw(dc);gm_draw_navigation(dc);return 1;}
 if(gm_page==27){gm_karaoke_sing_draw(dc);gm_draw_navigation(dc);return 1;}
 if(gm_page==28){gm_karaoke_search_draw(dc);gm_draw_navigation(dc);return 1;}
 if(gm_page==29){gm_globe_draw(dc);gm_draw_navigation(dc);return 1;}
 if(gm_page==30){gm_chat_draw(dc);gm_draw_navigation(dc);return 1;}
 if(gm_page==31){gm_map_draw(dc);gm_draw_navigation(dc);return 1;}
 if(gm_page==32){gm_decades_draw(dc);gm_stt_draw_header(dc,L("Decades"));gm_draw_navigation(dc);return 1;}
 if(gm_page==15){gm_wifi_draw(dc);gm_draw_navigation(dc);return 1;}
 if(gm_page==16){gm_wifi_password_draw(dc);gm_draw_navigation(dc);return 1;}
 if(gm_page==2&&bt_menu_open){bluetooth_menu_draw(dc);gm_draw_navigation(dc);return 1;}
 if(gm_page==5){gm_clock_draw(dc);
  shape(dc,1,30,395,350,26,16,rgb(227,255,251),rgb(72,117,171),1);label(dc,L("Time zone / DST"),30,395,350,26,16,rgb(29,61,99),0);
  shape(dc,1,410,395,350,26,16,rgb(227,255,251),rgb(72,117,171),1);label(dc,L("12 / 24-hour format"),410,395,350,26,16,rgb(29,61,99),0);
  gm_draw_navigation(dc);return 1;}
 if(gm_page==6){gm_system_info_draw(dc);gm_draw_navigation(dc);return 1;}
 if(gm_page==7){gm_time_zone_draw(dc);gm_draw_navigation(dc);return 1;}
 if(gm_page==8){gm_clock_format_draw(dc);gm_draw_navigation(dc);return 1;}
 if(gm_page==9){gm_brightness_draw(dc);
  shape(dc,1,30,386,350,32,16,rgb(227,255,251),rgb(72,117,171),1);label(dc,L("Saved brightness"),30,386,350,32,18,rgb(29,61,99),0);
  shape(dc,1,410,386,350,32,16,rgb(227,255,251),rgb(72,117,171),1);label(dc,L("Day / night / automatic"),410,386,350,32,18,rgb(29,61,99),0);
  gm_draw_navigation(dc);return 1;}
 if(gm_page==10){gm_brightness_preference_draw(dc);gm_draw_navigation(dc);return 1;}
 if(gm_page==11){gm_dimmer_control_draw(dc);gm_draw_navigation(dc);return 1;}
 if(gm_page==12){gm_presets_draw(dc);gm_draw_navigation(dc);return 1;}
 if(gm_page==13){gm_storage_draw(dc);gm_draw_navigation(dc);return 1;}
 if(gm_page==1){items=gm_sources;count=GM_SRC_COUNT;}else if(gm_page==2){items=gm_phone;count=5;}else if(gm_page==3){items=gm_settings;count=8;}
 if(gm_page==4){gm_vehicle_status_draw(dc);gm_draw_navigation(dc);return 1;}
 for(i=0;i<count;i++){int x=gm_page==1?GM_SRC_LEFT+(i%GM_SRC_COLS)*GM_SRC_STEP_X:GM_HUB_LEFT+(i%2)*GM_HUB_STEP;
  int y=gm_page==1?GM_SRC_TOP+(i/GM_SRC_COLS)*GM_SRC_STEP_Y:74+(i/2)*82;
  int bw=gm_page==1?GM_SRC_WIDTH:GM_HUB_WIDTH,bh=gm_page==1?GM_SRC_HEIGHT:GM_HUB_HEIGHT,icon=-1,symbol=-1;
  if(gm_page==1){if(i<2)icon=GM_AERO_RADIO;else if(i==3)icon=GM_AERO_STORAGE;else if(i==7)icon=GM_AERO_PHONE;}
  else if(gm_page==2)icon=i==4?GM_AERO_STORAGE:i==5?GM_AERO_DISPLAY:GM_AERO_PHONE;
  else if(gm_page==3){static const int settings_icons[]={GM_AERO_SOUND,GM_AERO_CLOCK,GM_AERO_DISPLAY,GM_AERO_MIC,GM_AERO_INFO,GM_AERO_WIFI};if(i<6)icon=settings_icons[i];else symbol=GM_ICON_LIST;}
  if(gm_page==1&&icon<0)symbol=i==2?GM_ICON_WIFI:i==4?GM_ICON_DISC:GM_ICON_PLUG;
  if(gm_page>=1&&gm_page<=3){
   /* Hub tiles: one distinct icon per tile within each menu, plus a caption,
    * so no two tiles in a menu look alike. icon>=0: aero artwork; else symbol. */
   static const W*cap[3][9]={{L("FM / HD"),L("USB"),L("CD"),L("AUX"),L("Bluetooth"),L("Karaoke"),L("Net radio"),L("ChatGPT"),L("Decades")},
    {L("Contacts"),L("Calls"),L("Files"),L("CarPlay"),L("Mirror"),0,0,0,0},
    {L("Sound"),L("Clock"),L("Display"),L("Voice"),L("Info"),L("Wi-Fi"),L("Files"),0,0}};
   static const int aero[3][9]={{GM_AERO_RADIO,GM_AERO_STORAGE,-1,-1,GM_AERO_PHONE,GM_AERO_KARAOKE,-1,GM_AERO_MIC,GM_AERO_CLOCK},
    {-1,GM_AERO_PHONE,GM_AERO_STORAGE,GM_AERO_DISPLAY,-1,-1,-1,-1,-1},
    {GM_AERO_SOUND,GM_AERO_CLOCK,GM_AERO_DISPLAY,GM_AERO_MIC,GM_AERO_INFO,GM_AERO_WIFI,GM_AERO_STORAGE,-1,-1}};
   static const int sym[3][9]={{-1,-1,GM_ICON_DISC,GM_ICON_PLUG,-1,-1,GM_ICON_WIFI,-1,-1},
    {GM_ICON_CONTACTS,-1,-1,-1,GM_ICON_IPHONE,GM_ICON_UP,-1,-1,-1},
    {-1,-1,-1,-1,-1,-1,-1,GM_ICON_LIST,-1}};
   int m=gm_page-1,bob=gm_aero_bounce(x,y,bw,bh),longcap=0;const W*c=m==2&&i==7?(gm_radio_listview_get()?L("Radio: list"):L("Radio: globe")):cap[m][i];   /* 2.0.17: tap to switch */
   while(c[longcap])longcap++;
   gm_puffy_button(dc,x,y,bw,bh,1,0);
   if(m==0&&i==8)gm_dec_icon_draw(dc,0,x+8,y+(bh-56)/2+bob,56);   /* native G Market vintage radio dial for Decades */
   else if(aero[m][i]>=0)gm_aero_icon(dc,aero[m][i],x+8,y+(bh-56)/2+bob,56); /* artwork sizes: 32/40/56/64 only */else gm_symbol(dc,sym[m][i],x+12,y+(bh-48)/2+bob,48,1);
   if(m==1&&i==4)gm_symbol(dc,GM_ICON_PLAY,x+40,y+40+bob,20,1);
   label(dc,c,x+68,y,bw-72,bh,longcap>9?15:16,rgb(29,61,99),1);
   continue;}
  gm_puffy_button(dc,x,y,bw,bh,1,0);
  if(icon>=0)gm_aero_icon(dc,icon,x+(bw-64)/2,y+1+gm_aero_bounce(x,y,bw,bh),64);
  else gm_action_icon(dc,symbol,x,y,bw,bh,1);
 }
 gm_status_label(dc,controller_status,30,394,730,28,18,rgb(29,61,99),0);gm_draw_navigation(dc);return 1;
}
static int gm_page_tap(int x,int y){int i;
 if(gm_page==22&&gm_iphone_fullscreen()){gm_iphone_tap(x,y);return 1;}
 if(gm_status_tap(x,y))return 1;
 i=gm_nav_hit(x,y);if(i>=0){if(gm_page==16)gm_wifi_leave();if(gm_page==19)gm_microphone_close();if(gm_page==30)gm_chat_leave();if(gm_page==20)gm_carplay_leave();if(gm_page==22)gm_iphone_leave();if(gm_page==27)gm_karaoke_stop();if(gm_page==23&&gm_fx_source==GM_FX_SRC_PHONE)gm_files_stop_receiving();if(gm_page==31&&i!=5){gm_srch_close();gm_aerial_release();}gm_page=i==5?31:i;if(gm_page==31)gm_map_open_page();bt_menu_open=0;return 1;}
 /* Consume footer margins/gaps so the home scene cannot act underneath. */
 if(y>=GM_NAV_TOP)return 1;
 if(!gm_page)return 0;
 if(gm_page==14){gm_files_tap(x,y);return 1;}
 if(gm_page==23){gm_fx_tap(x,y);return 1;}
 if(gm_page==24){gm_cs_tap(x,y);return 1;}
 if(gm_page==25){gm_music_tap(x,y);return 1;}
 if(gm_page==26){gm_karaoke_tap(x,y);return 1;}
 if(gm_page==27){gm_karaoke_sing_tap(x,y);return 1;}
 if(gm_page==28){gm_karaoke_search_tap(x,y);return 1;}
 if(gm_page==29){gm_globe_tap(x,y);return 1;}
 if(gm_page==31){gm_map_tap(x,y);return 1;}
 if(gm_page==32){if(gm_stt_header_tap(x,y,GetTickCount()))return 1;gm_decades_tap(x,y);return 1;}
 if(gm_page==30){gm_chat_tap(x,y);return 1;}
 if(gm_page==15){gm_wifi_tap(x,y);return 1;}
 if(gm_page==16){gm_wifi_password_tap(x,y);return 1;}
 if(gm_page==2){
  if(bt_menu_open){bluetooth_menu_tap(x,y);return 1;}
  for(i=0;i<5;i++){int left=GM_HUB_LEFT+(i%2)*GM_HUB_STEP,top=74+(i/2)*82;
   if(x>=left&&x<left+GM_HUB_WIDTH&&y>=top&&y<top+70){if(i==4){gm_page=22;gm_iphone_open();}else if(i==3){gm_page=20;gm_carplay_open();}else if(i==2){gm_page=23;gm_fx_open_source(GM_FX_SRC_PHONE);}else bluetooth_menu_open_page(i==0?3:2);return 1;}}
  return 1;
 }
 if(gm_page==5){
  if(y>=395&&y<421){if(x>=30&&x<380){gm_page=7;gm_time_zone_open();return 1;}if(x>=410&&x<760){gm_page=8;gm_clock_format_open();return 1;}}
  gm_clock_tap(x,y);return 1;}
 if(gm_page==6){gm_system_info_tap(x,y);return 1;}
 if(gm_page==7){gm_time_zone_tap(x,y);return 1;}
 if(gm_page==8){gm_clock_format_tap(x,y);return 1;}
 if(gm_page==9){
  if(y>=386&&y<418){if(x>=30&&x<380){gm_page=10;gm_brightness_preference_open();return 1;}
   if(x>=410&&x<760){gm_page=11;gm_dimmer_control_open(app);return 1;}}
  if(x>=30&&x<760&&((y>=170&&y<218)||(y>=254&&y<302)))gm_dimmer_control_disable();
  gm_brightness_tap(x,y);return 1;}
 if(gm_page==10){gm_brightness_preference_tap(x,y);return 1;}
 if(gm_page==11){gm_dimmer_control_tap(x,y);return 1;}
 if(gm_page==12){gm_presets_tap(x,y);return 1;}
 if(gm_page==17){if(gm_stt_header_tap(x,y,GetTickCount()))return 1;gm_tuner_tap(x,y);return 1;}
 if(gm_page==18){gm_sound_page_tap(x,y);return 1;}
 if(gm_page==19){gm_microphone_tap(x,y);return 1;}
 if(gm_page==20){gm_carplay_tap(x,y);return 1;}
 if(gm_page==21){gm_lyrics_tap(x,y);return 1;}
 if(gm_page==22){gm_iphone_tap(x,y);return 1;}
 if(gm_page==13){gm_storage_tap(x,y);return 1;}
 if(gm_page==4){gm_vehicle_status_tap(x,y);return 1;}
 if(gm_page==3){
  for(i=0;i<8;i++){int left=GM_HUB_LEFT+(i%2)*GM_HUB_STEP,top=74+(i/2)*82;
   if(x>=left&&x<left+GM_HUB_WIDTH&&y>=top&&y<top+70){
    if(i==7){int on=!gm_radio_listview_get();int ok=gm_radio_listview_set(on);gm_ui_sound(GM_SFX_SELECT);   /* 2.0.17: Internet radio as a globe or a list */
     controller_status=!ok?L("Radio view changed (could not be saved)."):on?L("Internet radio will show a country list."):L("Internet radio will show the globe.");return 1;}
    if(i==6){gm_page=23;gm_fx_open();return 1;}
    if(i==0){gm_page=18;gm_sound_page_open();return 1;}
    if(i==1){gm_page=5;gm_clock_open();return 1;}
    if(i==2){gm_page=9;gm_brightness_open(app);return 1;}
    if(i==3){gm_page=19;gm_microphone_open();return 1;}
    if(i==4){gm_page=6;gm_system_info_open();return 1;}
    if(i==5){gm_page=15;gm_wifi_open();return 1;}
   }
  }
 }
 if(gm_page==1){
  i=gm_source_hit(x,y);if(i==5){gm_karaoke_open();gm_ui_sound(GM_SFX_OPEN);return 1;}
  if(i==6){gm_page=29;gm_globe_open();return 1;}if(i==7){gm_page=30;gm_chat_open();return 1;}
  if(i==8){gm_page=32;gm_decades_open();return 1;}if(i>8)return 1;if(i>=0){i=gm_source_map[i];if(i==7)gm_bt_devices_open(1);
   else if(i==4){gm_page=24;gm_cs_open(GM_MODE_CD);}
   else if(i==6){gm_page=24;gm_cs_open(GM_MODE_AUX);}
   else if(i==3){if(gm_music_active)gm_page=25;else{gm_page=13;gm_storage_open();}}
   else if(i<2){gm_page=17;}
   else gm_ui_command(GM_SOURCE,i+1);return 1;}}
 controller_status=L("This function is awaiting a verified adapter.");gm_ui_sound(GM_SFX_ERROR);return 1;
}

/* Event sounds: page open/back, iPhone / mirror / USB drive connect and
 * disconnect, iPhone faults, and a start-up jingle. Polled from the UI timer. */
static int gm_events_depth(int page){return page==0?0:page<=4?1:2;}
static void gm_events_poll(U32 now){static U32 started,primed,last_page,iphone,stream,usb,fault;U32 v;
 gm_heartbeat_step_set(40);gm_boot_poll(now);gm_heartbeat_step_set(41);gm_cam_poll(now);gm_heartbeat_step_set(42);gm_karaoke_poll(now);gm_heartbeat_step_set(43);
 {static int forced=-1;int home=!gm_page&&!bt_menu_open,factory_music=(controller_active_source>=0&&controller_active_source<=3)||controller_authority==0x20||controller_authority==0x12;
  if(forced<0){W p[280];forced=gm_boot_sibling(p,L("KK-GROOVE-EMULATOR-ONLY.marker"))&&GetFileAttributesW(p)!=0xffffffffu;}   /* emulator preview only; package_usb.py refuses it */
  if(forced)factory_music=1;
  /* Media mode: the generic snapshot has no source, but the mode module keeps
   * the car's own E0 14 report (radio, CD, AUX, Bluetooth audio). Not when muted. */
  {GM_U32 src=0,auth=0,wr=0;if(gm_runtime_source(&src,&auth,&wr)&&gm_car_source_kind(src)>=0&&gm_car_source_kind(src)!=GM_USB&&!gm_car_muted())factory_music=1;}
  kk_listen_poll(now,home,factory_music);gm_heartbeat_step_set(44);if(home)kk_fx_update(now);gm_heartbeat_step_set(45);}
 if(!started){started=now|1u;last_page=(U32)gm_page;gm_iphone_presence_wanted=1;return;}
 if(!primed){if((U32)(now-started)<1500)return;primed=1;
  iphone=(U32)gm_iphone_present();stream=(U32)gm_iphone_streaming();usb=(U32)gm_usb_present();gm_ui_sound(GM_SFX_BOOT);return;}
 if((U32)gm_page!=last_page){gm_ui_sound(gm_events_depth(gm_page)<gm_events_depth((int)last_page)?GM_SFX_BACK:GM_SFX_OPEN);last_page=(U32)gm_page;}
 v=(U32)gm_iphone_present();if(v!=iphone){gm_ui_sound(v?GM_SFX_CONNECT:GM_SFX_DISCONNECT);iphone=v;}
 v=(U32)gm_iphone_streaming();if(v!=stream){gm_ui_sound(v?GM_SFX_CONNECT:GM_SFX_DISCONNECT);stream=v;}
 v=(U32)gm_usb_present();if(v!=usb){gm_ui_sound(v?GM_SFX_CONNECT:GM_SFX_DISCONNECT);usb=v;}
 v=gm_iphone_status_valid&&gm_iphone_status.state==GM_IP_FAULT&&gm_iphone_status.error!=0x212c;
 if(gm_iphone_mirror_valid&&gm_iphone_mirror.state==GM_IP_FAULT&&gm_iphone_mirror.error!=0x212c)v=1;
 if(v&&!fault)gm_ui_sound(GM_SFX_ERROR);fault=v;
}

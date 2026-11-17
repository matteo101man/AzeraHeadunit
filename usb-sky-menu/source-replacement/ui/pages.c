#include "touch-layout.h"
#include "keyboard-policy.h"
#include "aero-icons.c"
#include "action-icons.c"
static int gm_page; /* 0 retains the original sky/K.K. scene */
#include "clock-format.c"
#include "clock.c"
#include "boot-health.c"
#include "rear-camera.c"
#include "system-info.c"
static int gm_lyrics_select(const W*);
static int gm_music_is_audio(const W*);static void gm_music_play(const W*);
#include "storage.c"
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
#include "toast.c"
#include "music-player.c"
#include "karaoke.c"
#include "lyrics.c"
static void gm_dimmer_control_disable(void);
#include "brightness-preference.c"
#include "dimmer-control.c"
#include "vehicle-status.c"
#include "radio-presets.c"
#include "radio-controls.c"
static const W*gm_page_titles[]={L("Home"),L("Sources"),L("Phone"),L("Settings"),L("Vehicle"),L("Clock / date"),L("System information"),L("Time zone / DST"),L("Clock format"),L("Display brightness"),L("Saved brightness"),L("Display dimming"),L("Radio presets"),L("USB / SSD files"),L("File transfers"),L("Wi-Fi"),L("Wi-Fi password"),L("Radio controls"),L("Sound"),L("Microphone"),L("CarPlay"),L("Lyrics"),L("iPhone screen"),L("Head unit files"),L("Car source"),L("Now playing"),L("Karaoke"),L("Karaoke"),L("Search songs")};
/* Visible Sources tiles, mapped to the original source indices so each keeps its
 * behaviour (1 FM, 3 USB, 4 CD, 6 AUX, 7 Bluetooth). AM, Satellite and iPod removed. */
static const W*gm_sources[]={L("FM / HD"),L("USB"),L("CD"),L("AUX"),L("Bluetooth"),L("Karaoke")};
static const int gm_source_map[]={1,3,4,6,7};
static const W*gm_settings[]={L("Sound / amplifier"),L("Clock / date"),L("Display / dimmer"),L("Voice commands"),L("System information"),L("Wi-Fi"),L("Lyrics"),L("Files")};
static const W*gm_phone[]={L("Pair / saved phones"),L("Music controls"),L("Saved contacts"),L("Call controls"),L("File transfers"),L("CarPlay"),L("iPhone screen")};
/* The bottom bar only changes with the selected page (and during a tap bounce),
 * so it is drawn live once per page and then copied from a cache: drawing its
 * rounded buttons and alpha-blended icons every frame cost ~80 ms in the emulator. */
static CACHE gm_nav_cache;static int gm_nav_key=-1;
static void gm_draw_navigation(H dc){int i,key=gm_page*2+(bt_menu_open?1:0);
 int bouncing=tap_active&&tap_y>=GM_NAV_TOP&&(U32)(GetTickCount()-tap_started)<320;
 if(!bouncing&&gm_nav_cache.dc&&gm_nav_key==key){
  for(i=0;i<GM_NAV_COUNT;i++)gm_key_target(GM_NAV_LEFT+i*GM_NAV_STEP,GM_NAV_TOP,GM_NAV_WIDTH,GM_NAV_HEIGHT,1);
  BitBlt(dc,0,GM_NAV_TOP,800,480-GM_NAV_TOP,gm_nav_cache.dc,0,0,0x00cc0020);
 }else{
  for(i=0;i<GM_NAV_COUNT;i++){int x=GM_NAV_LEFT+i*GM_NAV_STEP;
   gm_puffy_button(dc,x,GM_NAV_TOP,GM_NAV_WIDTH,GM_NAV_HEIGHT,1,gm_page==i);
   gm_aero_icon(dc,i,x+(GM_NAV_WIDTH-40)/2,GM_NAV_TOP+3+gm_aero_bounce(x,GM_NAV_TOP,GM_NAV_WIDTH,GM_NAV_HEIGHT),40);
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
 bluetooth_menu_background(dc);label(dc,gm_page_titles[gm_page],30,18,730,38,26,rgb(29,61,99),0);
 if(gm_page==17){gm_tuner_draw(dc);gm_draw_navigation(dc);return 1;}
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
 if(gm_page==1){items=gm_sources;count=6;}else if(gm_page==2){items=gm_phone;count=7;}else if(gm_page==3){items=gm_settings;count=8;}
 if(gm_page==4){gm_vehicle_status_draw(dc);gm_draw_navigation(dc);return 1;}
 for(i=0;i<count;i++){int x=GM_HUB_LEFT+(i%2)*GM_HUB_STEP,y=74+(i/2)*82,icon=-1,symbol=-1;
  if(gm_page==1){if(i<2)icon=GM_AERO_RADIO;else if(i==3)icon=GM_AERO_STORAGE;else if(i==7)icon=GM_AERO_PHONE;}
  else if(gm_page==2)icon=i==4?GM_AERO_STORAGE:i==5?GM_AERO_DISPLAY:GM_AERO_PHONE;
  else if(gm_page==3){static const int settings_icons[]={GM_AERO_SOUND,GM_AERO_CLOCK,GM_AERO_DISPLAY,GM_AERO_MIC,GM_AERO_INFO,GM_AERO_WIFI};if(i<6)icon=settings_icons[i];else symbol=GM_ICON_LIST;}
  if(gm_page==1&&icon<0)symbol=i==2?GM_ICON_WIFI:i==4?GM_ICON_DISC:GM_ICON_PLUG;
  if(gm_page>=1&&gm_page<=3){
   /* Hub tiles: one distinct icon per tile within each menu, plus a caption,
    * so no two tiles in a menu look alike. icon>=0: aero artwork; else symbol. */
   static const W*cap[3][8]={{L("FM / HD"),L("USB"),L("CD"),L("AUX"),L("Bluetooth"),L("Karaoke"),0,0},
    {L("Pair phone"),L("Music"),L("Contacts"),L("Calls"),L("Files"),L("CarPlay"),L("Mirror"),0},
    {L("Sound"),L("Clock"),L("Display"),L("Voice"),L("Info"),L("Wi-Fi"),L("Lyrics"),L("Files")}};
   static const int aero[3][8]={{GM_AERO_RADIO,GM_AERO_STORAGE,-1,-1,GM_AERO_PHONE,GM_AERO_KARAOKE,-1,-1},
    {-1,-1,-1,GM_AERO_PHONE,GM_AERO_STORAGE,GM_AERO_DISPLAY,-1,-1},
    {GM_AERO_SOUND,GM_AERO_CLOCK,GM_AERO_DISPLAY,GM_AERO_MIC,GM_AERO_INFO,GM_AERO_WIFI,-1,GM_AERO_STORAGE}};
   static const int sym[3][8]={{-1,-1,GM_ICON_DISC,GM_ICON_PLUG,-1,-1,-1,-1},
    {GM_ICON_PLUS,GM_ICON_PLAY,GM_ICON_CONTACTS,-1,-1,-1,GM_ICON_IPHONE,-1},
    {-1,-1,-1,-1,-1,-1,GM_ICON_LIST,-1}};
   int m=gm_page-1,bob=gm_aero_bounce(x,y,GM_HUB_WIDTH,GM_HUB_HEIGHT),longcap=0;const W*c=cap[m][i];
   while(c[longcap])longcap++;
   gm_puffy_button(dc,x,y,GM_HUB_WIDTH,GM_HUB_HEIGHT,1,0);
   if(aero[m][i]>=0)gm_aero_icon(dc,aero[m][i],x+4,y+7+bob,56); /* artwork sizes: 32/40/56/64 only */else gm_symbol(dc,sym[m][i],x+8,y+10+bob,48,1);
   if(m==1&&i==6)gm_symbol(dc,GM_ICON_PLAY,x+40,y+40+bob,20,1);
   label(dc,c,x+62,y,GM_HUB_WIDTH-66,GM_HUB_HEIGHT,longcap>9?14:15,rgb(29,61,99),1);
   continue;}
  gm_puffy_button(dc,x,y,GM_HUB_WIDTH,GM_HUB_HEIGHT,1,0);
  if(icon>=0)gm_aero_icon(dc,icon,x+(GM_HUB_WIDTH-64)/2,y+1+gm_aero_bounce(x,y,GM_HUB_WIDTH,GM_HUB_HEIGHT),64);
  else gm_action_icon(dc,symbol,x,y,GM_HUB_WIDTH,GM_HUB_HEIGHT,1);
 }
 gm_status_label(dc,controller_status,30,394,730,28,18,rgb(29,61,99),0);gm_draw_navigation(dc);return 1;
}
static int gm_page_tap(int x,int y){int i;
 if(gm_page==22&&gm_iphone_fullscreen()){gm_iphone_tap(x,y);return 1;}
 if(gm_status_tap(x,y))return 1;
 i=gm_nav_hit(x,y);if(i>=0){if(gm_page==16)gm_wifi_leave();if(gm_page==19)gm_microphone_close();if(gm_page==20)gm_carplay_leave();if(gm_page==22)gm_iphone_leave();if(gm_page==27)gm_karaoke_stop();gm_page=i;bt_menu_open=0;return 1;}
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
 if(gm_page==15){gm_wifi_tap(x,y);return 1;}
 if(gm_page==16){gm_wifi_password_tap(x,y);return 1;}
 if(gm_page==2){
  if(bt_menu_open){bluetooth_menu_tap(x,y);return 1;}
  for(i=0;i<7;i++){int left=GM_HUB_LEFT+(i%2)*GM_HUB_STEP,top=74+(i/2)*82;
   if(x>=left&&x<left+GM_HUB_WIDTH&&y>=top&&y<top+70){if(i==6){gm_page=22;gm_iphone_open();}else if(i==5){gm_page=20;gm_carplay_open();}else if(i==4)gm_page=14;else bluetooth_menu_open_page(i==0?1:i==1?0:i==2?3:2);return 1;}}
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
 if(gm_page==17){gm_tuner_tap(x,y);return 1;}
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
    if(i==7){gm_page=23;gm_fx_open();return 1;}
    if(i==0){gm_page=18;gm_sound_page_open();return 1;}
    if(i==1){gm_page=5;gm_clock_open();return 1;}
    if(i==2){gm_page=9;gm_brightness_open(app);return 1;}
    if(i==3){gm_page=19;gm_microphone_open();return 1;}
    if(i==4){gm_page=6;gm_system_info_open();return 1;}
    if(i==5){gm_page=15;gm_wifi_open();return 1;}
    if(i==6){gm_page=21;gm_lyrics_open();return 1;}
   }
  }
 }
 if(gm_page==1){
  i=gm_source_hit(x,y);if(i==5){gm_karaoke_open();gm_ui_sound(GM_SFX_OPEN);return 1;}if(i>5)return 1;if(i>=0){i=gm_source_map[i];if(i==7){gm_page=24;gm_cs_open(GM_MODE_LOCAL);}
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
 gm_boot_poll(now);gm_cam_poll(now);gm_karaoke_poll(now);
 {static int forced=-1;int home=!gm_page&&!bt_menu_open,factory_music=(controller_active_source>=0&&controller_active_source<=3)||controller_authority==0x20||controller_authority==0x12;
  if(forced<0){W p[280];forced=gm_boot_sibling(p,L("KK-GROOVE-EMULATOR-ONLY.marker"))&&GetFileAttributesW(p)!=0xffffffffu;}   /* emulator preview only; package_usb.py refuses it */
  if(forced)factory_music=1;
  kk_listen_poll(now,home,factory_music);if(home)kk_fx_update(now);}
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

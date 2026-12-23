/* Car source page (Sources > CD / AUX / Bluetooth): asks the car's audio
 * controller to switch source with the request recovered from the factory
 * library, then shows what the car actually reports (E0 14 <source>). The car
 * routes these sources itself (AUX input, CD, the Bluetooth module's audio);
 * nothing here claims playback until the car reports the switch. */
static void gm_decades_cancel_autostart(void);
static U32 gm_cs_mode,gm_cs_at,gm_cs_result,gm_cs_reported;
static int gm_cs_matches(U32 mode,U32 source){
 return (mode==GM_MODE_CD&&(source==0xa1||source==0xa2))||(mode==GM_MODE_AUX&&source>=0xc0&&source<=0xc3)||
        (mode==GM_MODE_USB&&source==0xad)||(mode==GM_MODE_LOCAL&&source==0xc9)||(mode==GM_MODE_RADIO&&source>=0x70&&source<=0x83);}
static void gm_cs_request(void){gm_cs_at=GetTickCount();gm_cs_reported=0;gm_cs_result=gm_runtime_source_request(gm_cs_mode);
 gm_ui_sound(gm_cs_result==GM_ACCEPTED?GM_SFX_SELECT:GM_SFX_ERROR);}
static void gm_cs_open(U32 mode){gm_decades_cancel_autostart();gm_cs_mode=mode;gm_cs_request();}
static const W*gm_cs_name(U32 mode){return mode==GM_MODE_CD?L("CD"):mode==GM_MODE_AUX?L("AUX input"):mode==GM_MODE_LOCAL?L("Bluetooth audio"):mode==GM_MODE_USB?L("USB"):L("Radio");}
static void gm_cs_draw(H dc){U32 source=0,authority=0,written=0,now=GetTickCount();const W*line1,*line2=L("");int ok;
 gm_runtime_source(&source,&authority,&written);ok=gm_cs_matches(gm_cs_mode,source);
 if(ok&&!gm_cs_reported){gm_cs_reported=1;gm_ui_sound(GM_SFX_CONNECT);}
 shape(dc,1,80,72,640,230,22,rgb(241,251,255),rgb(72,117,171),2);
 if(gm_cs_mode==GM_MODE_CD)gm_symbol(dc,GM_ICON_DISC,360,86,80,1);
 else if(gm_cs_mode==GM_MODE_AUX)gm_symbol(dc,GM_ICON_PLUG,360,86,80,1);
 else gm_aero_icon(dc,GM_AERO_PHONE,368,86,64);
 label(dc,gm_cs_name(gm_cs_mode),80,172,640,34,24,rgb(29,61,99),1);
 if(gm_cs_result==GM_UNAVAILABLE&&gm_runtime_media_phase()){line1=L("Waiting for the car's controller.");line2=L("G Market is registering with the factory controller (UComH). Try again shortly.");}
 else if(gm_cs_result==GM_UNAVAILABLE){line1=L("The car's audio link isn't connected.");line2=L("G Market opens it only when it owns the head unit (factory media apps closed).");}
 else if(gm_cs_result!=GM_ACCEPTED){line1=L("The request couldn't be sent. Try again.");}
 else if(ok){line1=gm_cs_mode==GM_MODE_CD?L("The car switched to CD."):gm_cs_mode==GM_MODE_AUX?L("Now playing the AUX input through the car speakers."):L("Bluetooth audio selected. Play music on your phone.");
  line2=gm_cs_mode==GM_MODE_CD?L("Disc controls (track, pause) aren't wired up yet."):gm_cs_mode==GM_MODE_LOCAL?(bt_owner_available&&bt_owner_snapshot_ready&&bt_owner_connection==1&&bt_owner_selected>=0&&bt_owner_selected<bt_owner_count?bt_owner_names[bt_owner_selected]:L("No phone connected: tap Bluetooth devices.")):L("Adjust volume in Settings > Sound.");}
 else if(written==2){line1=L("Writing the request to the car failed.");}
 else if((U32)(now-gm_cs_at)<3000){line1=L("Asking the car to switch...");}
 else{line1=L("The car didn't switch.");line2=L("It didn't report the new source within 3 seconds.");}
 label(dc,line1,96,212,608,34,18,rgb(29,61,99),0);label(dc,line2,96,246,608,34,14,rgb(72,117,171),0);
 gm_puffy_button(dc,180,320,200,56,1,0);label(dc,L("Switch again"),180,320,200,56,17,rgb(29,61,99),1);
 gm_puffy_button(dc,420,320,200,56,1,0);label(dc,gm_cs_mode==GM_MODE_LOCAL?L("Bluetooth devices"):L("Sound settings"),420,320,200,56,17,rgb(29,61,99),1);
}
static void gm_cs_tap(int x,int y){
 if(y<320||y>=376)return;
 if(x>=180&&x<380){gm_cs_request();return;}
 if(x>=420&&x<620){if(gm_cs_mode==GM_MODE_LOCAL){gm_page=2;bluetooth_menu_open_page(1);}else{gm_page=18;gm_sound_page_open();}}
}

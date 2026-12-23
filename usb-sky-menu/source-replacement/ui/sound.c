/* Passive observed state and a local volume draft. Only explicit taps write. */
static GM_SOUND_VIEW gm_sound_page_view;
static int gm_sound_draft,gm_sound_draft_valid,gm_sound_dirty;
static void gm_sound_page_open(void){gm_sound_dirty=gm_sound_draft_valid=0;
 if(gm_runtime_sound(&gm_sound_page_view)&&gm_sound_page_view.capable){gm_sound_draft=(int)gm_sound_page_view.volume;gm_sound_draft_valid=1;}}
static void gm_sound_button(H dc,const W*text,int x,int y,int width,int height,int enabled){
 gm_puffy_button(dc,x,y,width,height,enabled,0);
 gm_action_caption(dc,text,x,y,width,height,enabled);
}
static void gm_sound_page_draw(H dc){W text[100],*end;int valid=gm_runtime_sound(&gm_sound_page_view),ready=valid&&gm_sound_page_view.capable&&!gm_sound_page_view.busy;
 if(valid&&gm_sound_page_view.capable&&!gm_sound_dirty){gm_sound_draft=(int)gm_sound_page_view.volume;gm_sound_draft_valid=1;}
 if(valid&&gm_sound_page_view.capable&&gm_sound_dirty&&!gm_sound_page_view.busy&&gm_sound_page_view.volume==(U32)gm_sound_draft&&gm_sound_page_view.result==GM_SOUND_OBSERVED)gm_sound_dirty=0;
 {const W*status=!valid||!gm_sound_page_view.capable?L("Sound unavailable. Select radio, then refresh status."):
  gm_sound_page_view.busy?L("Waiting for sound readback..."):gm_sound_page_view.result==GM_UNKNOWN?L("Last request outcome unknown; current state is shown."):
  gm_sound_page_view.result==GM_SOUND_OBSERVED?L("Requested value observed."):L("Sound controls ready.");
  if(!valid||!gm_sound_page_view.capable||gm_sound_page_view.result==GM_UNKNOWN)gm_status_badge(dc,gm_sound_page_view.result==GM_UNKNOWN?GM_ICON_ERROR:GM_ICON_UNAVAILABLE,status,372,48,56);
  else if(gm_sound_page_view.busy)gm_status_badge(dc,GM_ICON_LOADING,status,372,48,56);
  else label(dc,status,30,64,740,32,19,rgb(29,61,99),0);
 }
 end=controller_copy(text,L("Observed volume: "));
 if(valid&&gm_sound_page_view.capable){end=controller_number(end,(int)gm_sound_page_view.volume);end=controller_copy(end,L(" / 63    "));controller_copy(end,gm_sound_page_view.mute_code==1?L("Audio on"):gm_sound_page_view.mute_code==0x99?L("AV audio off"):L("Muted"));}
 else controller_copy(end,L("--"));label(dc,text,30,108,740,34,22,rgb(29,61,99),0);
 end=controller_copy(text,L("Volume draft: "));if(gm_sound_draft_valid)controller_number(end,gm_sound_draft);else controller_copy(end,L("--"));
 label(dc,text,30,158,740,40,26,rgb(29,61,99),0);
 gm_sound_button(dc,L("Lower"),30,218,230,60,ready&&gm_sound_draft_valid&&gm_sound_draft>0);
 gm_sound_button(dc,L("Apply volume"),285,218,230,60,ready&&gm_sound_draft_valid&&gm_sound_dirty);
 gm_sound_button(dc,L("Higher"),540,218,230,60,ready&&gm_sound_draft_valid&&gm_sound_draft<63);
 gm_sound_button(dc,valid&&gm_sound_page_view.capable&&gm_sound_page_view.mute_code!=1?L("Unmute"):L("Mute"),30,294,350,60,ready);
 gm_sound_button(dc,L("Refresh status"),420,294,350,60,valid&&gm_sound_page_view.owner_ok&&!gm_sound_page_view.busy);
 gm_sound_button(dc,L("Back to settings"),30,368,300,48,1);
 gm_sound_button(dc,kk_mic_on()?L("K.K. hears car music: On"):L("K.K. hears car music: Off"),360,368,410,48,1);   /* cabin microphone (kk-listen.c) */
}
static void gm_sound_page_tap(int x,int y){GM_SOUND_VIEW view;GM_U32 result=GM_UNAVAILABLE;
 if(x>=30&&x<330&&y>=368&&y<416){gm_sound_dirty=0;gm_page=3;return;}
 if(x>=360&&x<770&&y>=368&&y<416){kk_mic_toggle();gm_ui_sound(GM_SFX_SELECT);return;}
 if(!gm_runtime_sound(&view))return;
 if(x>=420&&x<770&&y>=294&&y<354){gm_runtime_sound_refresh();return;}
 if(!view.capable||view.busy)return;
 if(y>=218&&y<278){
  if(x>=30&&x<260&&gm_sound_draft_valid&&gm_sound_draft>0){gm_sound_draft--;gm_sound_dirty=1;return;}
  if(x>=540&&x<770&&gm_sound_draft_valid&&gm_sound_draft<63){gm_sound_draft++;gm_sound_dirty=1;return;}
  if(x>=285&&x<515&&gm_sound_draft_valid&&gm_sound_dirty)result=gm_runtime_sound_control(GM_VOLUME,gm_sound_draft);
 }else if(x>=30&&x<380&&y>=294&&y<354)result=gm_runtime_sound_control(GM_MUTE,view.mute_code==1?1:0);
 controller_status=result==GM_ACCEPTED?L("Sound request queued; awaiting matching readback."):result==GM_BUSY?L("Sound is busy. Wait for readback."):L("Sound request unavailable.");
}

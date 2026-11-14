/* Values are observed. A request never fabricates station or band readback. */
static GM_RADIO_VIEW gm_tuner_view;
static int gm_tuner_valid;
static void gm_tuner_button(H dc,const W*text,int x,int y,int width,int enabled,int selected){
 gm_puffy_button(dc,x,y,width,56,enabled,selected);
 if(!gm_action_caption(dc,text,x,y,width,56,enabled))label(dc,text,x,y,width,56,22,enabled?rgb(29,61,99):rgb(105,115,120),0);
}
static void gm_tuner_draw(H dc){W text[80],*end;int ready;
 gm_tuner_valid=gm_runtime_radio(&gm_tuner_view);ready=gm_tuner_valid&&gm_tuner_view.capable&&!gm_tuner_view.busy;
 gm_status_label(dc,!gm_tuner_valid||!gm_tuner_view.capable?L("Waiting for fresh radio status."):gm_tuner_view.busy?L("Request pending; waiting for station readback."):L("Radio controls ready."),30,64,740,30,20,rgb(29,61,99),0);
 end=controller_copy(text,L("Station: "));
 if(gm_tuner_valid&&gm_tuner_view.capable&&gm_tuner_view.frequency){end=controller_copy(end,gm_tuner_view.band==0x71?L("AM "):gm_tuner_view.band==0x82?L("FM2 "):L("FM1 "));gm_presets_frequency(end,gm_tuner_view.band,gm_tuner_view.frequency);}
 else controller_copy(end,L("--"));label(dc,text,30,104,740,32,24,rgb(29,61,99),0);
 gm_tuner_button(dc,L("AM"),30,150,230,ready,gm_tuner_view.capable&&gm_tuner_view.band==0x71);
 gm_tuner_button(dc,L("FM1"),285,150,230,ready,gm_tuner_view.capable&&gm_tuner_view.band==0x81);
 gm_tuner_button(dc,L("FM2"),540,150,230,ready,gm_tuner_view.capable&&gm_tuner_view.band==0x82);
 gm_tuner_button(dc,L("Tune down"),30,222,350,ready,0);gm_tuner_button(dc,L("Tune up"),420,222,350,ready,0);
 gm_tuner_button(dc,L("Seek down"),30,290,350,ready,0);gm_tuner_button(dc,L("Seek up"),420,290,350,ready,0);
 gm_tuner_button(dc,L("Presets"),30,358,350,1,0);gm_tuner_button(dc,L("Sources"),420,358,350,1,0);
}
static void gm_tuner_tap(int x,int y){GM_U32 operation=0,result;int argument=0;
 if(y>=358&&y<414){if(x>=30&&x<380){gm_page=12;gm_presets_open();}else if(x>=420&&x<770)gm_page=1;return;}
 if(y>=150&&y<206){operation=GM_BAND;if(x>=30&&x<260)argument=0x71;else if(x>=285&&x<515)argument=0x81;else if(x>=540&&x<770)argument=0x82;else return;}
 else if((y>=222&&y<278)||(y>=290&&y<346)){operation=y<278?GM_TUNE:GM_SEEK;if(x>=30&&x<380)argument=-1;else if(x>=420&&x<770)argument=1;else return;}
 if(!operation)return;result=gm_runtime_radio_control(operation,argument);
 controller_status=result==GM_ACCEPTED?L("Radio request queued; awaiting readback."):result==GM_OK?L("Already on this band."):result==GM_BUSY?L("Radio is busy. Wait for readback."):L("Radio controls are unavailable.");
}

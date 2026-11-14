
/* Factory camera takes priority. Call/voice screens may take foreground;
 * do not repeatedly steal it back. Never issue camera/audio commands here. */
static int (*gm_rear_state)(void);static int gm_camera_hidden;
static int gm_priority_blocked(void){
 if(!gm_rear_state)gm_rear_state=(void*)oemexport(GetModuleHandleW(L("LibSystem.dll")),L("lSystemGetRearViewState"));
 if(gm_rear_state&&gm_rear_state()!=0){if(app&&IsWindowVisible(app)){ShowWindow(app,0);gm_camera_hidden=1;logline(L("GMarket yields to factory rear-view camera."));}return 1;}
 if((bt_route_call&&bt_route_call()!=0)||(bt_route_voice&&bt_route_voice()!=0))return 1;
 return 0;
}
/* Coalesced queued refresh after OEM dispatch. Observations never call an OEM
 * decoder or submit a control request; fallback polling covers missed events. */
static U32 status_queued,status_event_at,status_last_latency_log,status_events;
static void status_update_schedule(void){
 if(!app||!IsWindow(app))return;status_events++;
 if(status_queued)return;status_queued=1;status_event_at=GetTickCount();
 if(!PostMessageW(app,0x8053,0,0))status_queued=0;
}
static void homebrew_foreground_sync(void){
 H front;U32 pid=0,other=0;RECT r;
 if(!app||!IsWindow(app)||gm_priority_blocked())return;front=GetForegroundWindow();
 GetWindowThreadProcessId(app,&pid);GetWindowThreadProcessId(front,&other);
 if(front!=app&&pid&&other==pid&&entryshot(front,&r,pid)){
  if(gm_camera_hidden){ShowWindow(app,5);gm_camera_hidden=0;logline(L("Rear-view ended: restoring GMarket over the factory audio screen."));}
  logline(L("OEM radio/sound/clock shot foreground: restoring open Homebrew popup."));
  SetWindowPos(app,(H)0,-16,0,0,0,0x41);
 }
}
static void status_update(void){
 U32 now=GetTickCount();int oldsource=controller_active_source,oldvolume=controller_volume,oldfreq=controller_frequency;
 status_polled=now;bluetooth_menu_poll();controller_poll();bluetooth_poll();
 if(bt_route_pending||bt_route_changed){controller_status=bluetooth_request_text();notice_until=now+(bt_route_pending?1200:1600);bt_route_changed=0;}
 if(controller_seek_active&&!bluetooth_source_active()){light_control(0);light_control(1);}
#ifndef AZERA_STANDALONE
 selected=bt_menu_open?3:controller_active_source;if(!bt_menu_open&&selected==3&&!bluetooth_source_active())selected=-1;
#endif
 if(oldsource>=0&&controller_active_source>=0&&oldsource!=controller_active_source)look_at(116,72+controller_active_source*82);
 else if(oldvolume>=0&&controller_volume>=0&&oldvolume!=controller_volume){light_control(controller_volume<oldvolume?2:3);look_at(controller_volume<oldvolume?300:714,400);}
 else if(oldfreq>0&&controller_frequency>0&&oldfreq!=controller_frequency){light_control(controller_frequency<oldfreq?0:1);look_at(controller_frequency<oldfreq?300:714,318);}
 if(status_queued){U32 age=now-status_event_at;status_queued=0;
  if(age>=250||now-status_last_latency_log>=10000u){W text[130],*out=controller_copy(text,L("Status refresh: queued_age_ms="));out=controller_number(out,age);out=controller_copy(out,L(" observed_events="));controller_number(out,status_events);logline(text);status_last_latency_log=now;}
 }
 homebrew_foreground_sync();
}

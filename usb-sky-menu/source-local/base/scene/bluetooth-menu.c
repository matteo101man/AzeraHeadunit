/* Homebrew Bluetooth pages. State comes from the original OEM getters;
 * sending a command never changes connection/source/playback state locally. */
static int bt_menu_open,bt_menu_page;
static W bt_saved_names[5][64];static int bt_saved_count;
static const W*bt_saved_status=L("Saved phones have not been read.");
static H bt_saved_thread;static U32 bt_saved_started;
static int bt_saved_result_count,bt_saved_slow;
static int(*bt_saved_exitcode)(H,U32*);
static int bluetooth_saved_name(W*out,const unsigned char*src){
 /* UTF-8, bounded to the original 33-byte friendly-name field. Never scan
  * adjacent fields for a missing terminator. Reject overlong/surrogate text. */
 int i=0,n=0;while(i<33&&src[i]){U32 cp=src[i++],min=0;int k=0;
  if(cp>=0xc2&&cp<=0xdf){cp&=31;k=1;min=0x80;}
  else if(cp>=0xe0&&cp<=0xef){cp&=15;k=2;min=0x800;}
  else if(cp>=0xf0&&cp<=0xf4){cp&=7;k=3;min=0x10000;}
  else if(cp>=0x80)return 0;
  while(k--){if(i>=33||(src[i]&0xc0)!=0x80)return 0;cp=(cp<<6)|(src[i++]&63);}
  if(cp<min||cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff)||cp<32||cp==127)return 0;
  if(cp>0xffff){cp-=0x10000;out[n++]=(W)(0xd800+(cp>>10));out[n++]=(W)(0xdc00+(cp&1023));}
  else out[n++]=(W)cp;
 }if(i>=33||!n)return 0;out[n]=0;return 1;
}
static U32 bluetooth_saved_worker(void*unused){
 unsigned char data[760] __attribute__((aligned(8))),extra[8] __attribute__((aligned(8)));
 H core=GetModuleHandleW(L("coredll.dll")),h;U32 got=0,tail=0;int ok,i,count;
 int(*readfile)(H,void*,U32,U32*,void*)=(void*)oemexport(core,L("ReadFile"));
 (void)unused;bt_saved_result_count=0;
 if(!readfile)return 1;
 h=CreateFileW(L("\\DiskA3\\Bluetooth\\bt_backup.dat"),0x80000000u,3,0,3,0x80,0);
 if(h==(H)0xffffffffu)return 2;
 ok=readfile(h,data,760,&got,0)&&got==760;
 if(ok)ok=readfile(h,extra,1,&tail,0)&&tail==0;
 if(!CloseHandle(h))ok=0;
 if(!ok)return 3;
 count=data[0x2f4];if(count>5)return 4;
 for(i=0;i<count;i++)if(!bluetooth_saved_name(bt_saved_names[i],data+i*92+0x17)){
  return 5;
 }
 bt_saved_result_count=count;return 0;
}
static void bluetooth_menu_poll(void){U32 result=259;
 if(!bt_saved_thread||!bt_saved_exitcode)return;
 /* A completed thread is the publication boundary for the parsed rows.
  * Never wait or terminate a thread blocked in a filesystem driver. */
 if(!bt_saved_exitcode(bt_saved_thread,&result)||result==259){
  if(!bt_saved_slow&&GetTickCount()-bt_saved_started>=2500u){
   bt_saved_slow=1;bt_saved_status=L("Phone list read is slow; other controls remain available.");
   logline(L("BT saved phones: background read still pending; no UI wait or duplicate worker."));
  }return;
 }
 CloseHandle(bt_saved_thread);bt_saved_thread=0;
 if(result==0){bt_saved_count=bt_saved_result_count;bt_saved_status=bt_saved_count?L("Saved pairing history; current connection is separate."):L("No saved phones in the factory backup.");}
 else bt_saved_status=result==2?L("Saved phone list missing or busy."):result==4?L("Saved phone count invalid."):result==5?L("Saved phone names malformed."):L("Saved phone file unreadable or wrong size.");
 logline(result?L("BT saved phones: background read failed; file left untouched."):L("BT saved phones: read-only list refreshed; no connection inferred or file write."));
}
static void bluetooth_saved_refresh(void){H core;H(*create)(void*,U32,U32(*)(void*),void*,U32,U32*);
 bluetooth_menu_poll();if(bt_saved_thread)return;
 bt_saved_count=0;bt_saved_result_count=0;bt_saved_slow=0;
 core=GetModuleHandleW(L("coredll.dll"));create=(void*)oemexport(core,L("CreateThread"));
 bt_saved_exitcode=(void*)oemexport(core,L("GetExitCodeThread"));
 if(!create||!bt_saved_exitcode){bt_saved_status=L("Saved phone background reader unavailable.");logline(L("BT saved phones: thread APIs unavailable; no synchronous read attempted."));return;}
 bt_saved_status=L("Reading saved phones...");bt_saved_started=GetTickCount();
 bt_saved_thread=create(0,0,bluetooth_saved_worker,0,0,0);
 if(!bt_saved_thread){bt_saved_status=L("Saved phone background reader could not start.");logline(L("BT saved phones: worker launch failed; no synchronous read attempted."));}
}
static void bluetooth_menu_button(H dc,const W*text,int x,int y,int width,int enabled){
 shape(dc,1,x,y,width,38,22,enabled?rgb(216,243,249):rgb(225,231,225),rgb(72,117,171),2);
 label(dc,text,x+3,y+1,width-6,36,18,enabled?rgb(29,61,99):rgb(105,121,131),0);
}
static void bluetooth_menu_show(void){
 bt_menu_open=1;bt_menu_page=0;selected=3;bluetooth_poll();
 logline(L("Homebrew Bluetooth music menu opened; OEM connection/source state only."));
}
static void bluetooth_menu_draw(H dc){W text[180],*out;int idle;
 if(!bt_menu_open)return;idle=bluetooth_route_idle();
 shape(dc,1,214,82,582,331,30,rgb(110,160,197),rgb(110,160,197),1);
 shape(dc,1,218,78,574,331,30,rgb(255,253,230),rgb(72,117,171),3);
 label(dc,L("Bluetooth"),232,83,425,29,24,rgb(29,61,99),0);
 bluetooth_menu_button(dc,L("Back"),696,84,84,1);
 bluetooth_menu_button(dc,L("Music"),232,124,170,bt_menu_page!=0);
 bluetooth_menu_button(dc,L("Phones"),417,124,170,bt_menu_page!=1);
 bluetooth_menu_button(dc,L("Details"),602,124,178,bt_menu_page!=2);
 if(bt_menu_page==0){
  label(dc,bluetooth_connection_text(),231,170,548,28,20,rgb(29,61,99),0);
  label(dc,bluetooth_source_active()?L("Audio source: Bluetooth"):bt_route_pending?L("Audio source: waiting for Hyundai"):L("Audio source: Bluetooth not active"),231,201,548,24,17,rgb(72,117,171),0);
  label(dc,bluetooth_song_text(),231,231,548,25,16,rgb(72,117,171),0);
  bluetooth_menu_button(dc,L("Previous"),232,266,170,bluetooth_connected()&&idle);
  bluetooth_menu_button(dc,L("Next"),417,266,170,bluetooth_connected()&&idle);
  bluetooth_menu_button(dc,L("Use Bluetooth"),602,266,178,bluetooth_route_available()&&idle&&!bt_route_pending);
  label(dc,L("Phone music starts with the factory source request."),231,310,548,25,16,rgb(29,61,99),0);
  label(dc,bluetooth_request_text(),231,340,548,53,16,rgb(29,61,99),0);
 }else if(bt_menu_page==1){int i;
  label(dc,L("Saved phones"),231,169,408,30,21,rgb(29,61,99),0);
  bluetooth_menu_button(dc,L("Refresh"),658,168,122,1);
  for(i=0;i<bt_saved_count;i++){shape(dc,1,234,211+i*25,542,24,12,rgb(227,255,251),rgb(72,117,171),1);label(dc,bt_saved_names[i],242,211+i*25,526,24,17,rgb(29,61,99),0);}
  label(dc,bt_saved_status,231,339,548,27,15,rgb(72,117,171),0);
  label(dc,L("Pairing / choosing a phone still require Hyundai."),231,374,548,25,17,rgb(29,61,99),0);
 }else{
  out=controller_copy(text,L("Module: "));controller_copy(out,bt_module_status==1?L("available"):bt_music_status==1?L("music connected; module flag not reported"):bt_module_status==0?L("not reported"):L("unknown"));
  label(dc,text,231,171,548,25,18,rgb(29,61,99),0);
  out=controller_copy(text,L("OEM music state: "));out=controller_signed_number(out,bt_music_status);out=controller_copy(out,L("    Audio authority: "));controller_signed_number(out,bt_sound_authority);
  label(dc,text,231,207,548,25,18,rgb(29,61,99),0);
  label(dc,idle?L("Factory call / voice state: idle"):L("Factory call / voice state: busy or unknown"),231,243,548,25,18,rgb(29,61,99),0);
  label(dc,L("Song title / artist and play state: unavailable"),231,279,548,25,17,rgb(72,117,171),0);
  bluetooth_menu_button(dc,L("Save BT report"),232,313,240,1);
  label(dc,L("Logs continue after Return"),480,315,300,32,16,rgb(72,117,171),0);
  label(dc,L("Car audio confirmation is still required."),231,355,548,30,17,rgb(72,117,171),0);
 }
}
static int bluetooth_menu_tap(int x,int y){
 if(!bt_menu_open)return 0;
 if(x<218||x>=792||y<78||y>=409)return 0;
 if(x>=696&&y>=84&&y<122){bt_menu_open=0;logline(L("Bluetooth menu Back; audio routing preserved."));return 1;}
 if(y>=124&&y<162){if(x>=232&&x<402)bt_menu_page=0;else if(x>=417&&x<587){bt_menu_page=1;bluetooth_saved_refresh();}else if(x>=602&&x<780)bt_menu_page=2;return 1;}
 if(bt_menu_page==1&&x>=658&&x<780&&y>=168&&y<206){bluetooth_saved_refresh();return 1;}
 if(bt_menu_page==2&&x>=232&&x<472&&y>=313&&y<351){bt_diag_mark_report();return 1;}
 if(bt_menu_page==0&&y>=266&&y<304){
  bluetooth_poll();
  if(x>=602&&x<780)bluetooth_select_source();
  else if((x>=232&&x<402)||(x>=417&&x<587)){
   if(bluetooth_route_idle()){if(x<402)bluetooth_previous();else bluetooth_next();}
   else bt_request_status=L("Bluetooth control held: voice/call status busy or unavailable.");
  }
  controller_status=bluetooth_request_text();notice_until=GetTickCount()+3800;logline(controller_status);
 }
 return 1;
}

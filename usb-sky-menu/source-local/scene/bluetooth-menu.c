/* Homebrew Bluetooth pages. State comes from the original OEM getters;
 * sending a command never changes connection/source/playback state locally. */
static int bt_menu_open,bt_menu_page;
static CACHE bt_modal_sky;
static void bluetooth_menu_background(H dc){int y;U32 sky;H target;
 if(!bt_modal_sky.dc&&cache_create(&bt_modal_sky,dc,800,480)){
  target=bt_modal_sky.dc;for(y=0;y<480;y+=8){sky=y<240?rgb(160,212,234):rgb(160+(y-240)*62/240,212+(y-240)*19/240,234+(y-240)*4/240);shape(target,0,0,y,800,8,0,sky,sky,1);}
 }
 if(bt_modal_sky.dc)BitBlt(dc,0,0,800,480,bt_modal_sky.dc,0,0,0x00cc0020);
 else for(y=0;y<480;y+=8){sky=y<240?rgb(160,212,234):rgb(160+(y-240)*62/240,212+(y-240)*19/240,234+(y-240)*4/240);shape(dc,0,0,y,800,8,0,sky,sky,1);}
}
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
 bluetooth_owner_poll();
 if(bt_menu_open){bluetooth_owner_probe();if(bt_menu_page==1&&!bt_owner_thread&&bt_owner_available&&GetTickCount()-bt_owner_snapshot_at>=2000u)bluetooth_owner_phones_refresh();}
 if(bt_menu_open&&bt_menu_page==2&&!bt_owner_thread&&bt_owner_available&&GetTickCount()-bt_call_at>=1000u)bluetooth_owner_start(BT_OWNER_CALL_STATE);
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
 if(!bt_owner_thread)bluetooth_owner_start(AB_PING);
 logline(L("Homebrew Bluetooth music menu opened; OEM connection/source state only."));
}
static const W*bluetooth_call_text(void){if(!bt_call_ready)return L("Phone call state unavailable");
 if(bt_call_state==255)return L("Phone ready");if(bt_call_state==0)return L("Call connected");if(bt_call_state==1)return L("Call held");if(bt_call_state==2||bt_call_state==3||bt_call_state==8)return L("Outgoing call");if(bt_call_state==4||bt_call_state==5)return L("Incoming / waiting call");return L("Phone call state unknown");}
static void bluetooth_dial_key(unsigned char ch){int n=0;if(bt_owner_thread)return;
 if(bt_call_ready&&bt_call_state==0){if(ch!=8&&ch!='+')bluetooth_owner_call(AB_DTMF,ch);return;}
 while(n<32&&bt_dial_number[n])n++;if(ch==8){if(n)n--;}else if(n<32&&(ch!='+'||n==0))bt_dial_number[n++]=ch;
 {int i;for(i=n;i<40;i++)bt_dial_number[i]=0;}bt_dial_contact_identity=0;for(n=0;n<40;n++)bt_dial_display[n]=bt_dial_number[n];
}
static void bluetooth_contact_choose(int row,int kind){int i,n=0;const W*number;
 if(bt_owner_thread||!bt_contacts_ready||row>=bt_contacts_count)return;number=bt_contacts_numbers[row][kind];
 for(i=0;number[i]&&i<34;i++){W ch=number[i];if((ch>='0'&&ch<='9')||(ch=='+'&&n==0)){if(n>=32)return;bt_dial_number[n++]=(unsigned char)ch;}else if(ch!=' '&&ch!='-'&&ch!='('&&ch!=')')return;}
 bt_dial_number[n]=0;for(i=n+1;i<40;i++)bt_dial_number[i]=0;for(i=0;i<40;i++)bt_dial_display[i]=bt_dial_number[i];
 bt_dial_contact_identity=bt_contacts_identity;bt_menu_page=2;bt_call_ready=0;bt_call_at=0;bt_request_status=L("Contact selected. Review number, then tap Call.");
}
static void bluetooth_menu_draw(H dc){W text[180],*out;int idle;
 if(!bt_menu_open)return;idle=bluetooth_route_idle();
 shape(dc,1,214,82,582,331,30,rgb(110,160,197),rgb(110,160,197),1);
 shape(dc,1,218,78,574,331,30,rgb(255,253,230),rgb(72,117,171),3);
 label(dc,L("Bluetooth"),232,83,425,29,24,rgb(29,61,99),0);
 bluetooth_menu_button(dc,L("Back"),696,84,84,1);
 bluetooth_menu_button(dc,L("Music"),232,124,130,bt_menu_page!=0);
 bluetooth_menu_button(dc,L("Phones"),370,124,130,bt_menu_page!=1);
 bluetooth_menu_button(dc,L("Calls"),508,124,130,bt_menu_page!=2);
 bluetooth_menu_button(dc,L("Details"),646,124,134,bt_menu_page!=4);
 if(bt_menu_page==0){
  label(dc,bluetooth_connection_text(),231,170,548,28,20,rgb(29,61,99),0);
  label(dc,bluetooth_source_active()?L("Audio source: Bluetooth"):bt_route_pending?L("Audio source: waiting for Hyundai"):L("Audio source: Bluetooth not active"),231,201,548,24,17,rgb(72,117,171),0);
  label(dc,gm_usb_present()?L("USB can interrupt Bluetooth. Test with the drive removed."):L("USB removed: Bluetooth speaker playback can be checked."),231,231,548,25,15,rgb(72,117,171),0);
  bluetooth_menu_button(dc,L("Previous"),232,266,170,bluetooth_connected()&&idle);
  bluetooth_menu_button(dc,L("Next"),417,266,170,bluetooth_connected()&&idle);
  bluetooth_menu_button(dc,L("Use Bluetooth"),602,266,178,bluetooth_route_available()&&idle&&!bt_route_pending);
  bluetooth_menu_button(dc,L("Play"),232,310,170,bt_owner_available&&!bt_owner_thread&&idle&&bluetooth_source_active());
  bluetooth_menu_button(dc,L("Pause"),417,310,170,bt_owner_available&&!bt_owner_thread&&idle&&bluetooth_source_active());
  if(bt_owner_available)bluetooth_menu_button(dc,L("Stop"),602,310,178,!bt_owner_thread&&idle&&bluetooth_source_active());
  else label(dc,L("Service unavailable"),602,313,178,34,15,rgb(72,117,171),0);
  label(dc,bluetooth_request_text(),231,354,548,43,16,rgb(29,61,99),0);
 }else if(bt_menu_page==1){int i;
  if(bt_owner_available){
   bluetooth_menu_button(dc,L("Add phone"),232,168,170,!bt_owner_thread&&idle&&bt_owner_connection!=1&&bt_owner_count<5);
   bluetooth_menu_button(dc,L("Cancel pairing"),417,168,170,!bt_owner_thread&&idle&&bt_owner_pairing);
   bluetooth_menu_button(dc,L("Refresh"),658,168,122,!bt_owner_thread);
   if(bt_owner_snapshot_ready)for(i=0;i<bt_owner_count;i++){
    shape(dc,1,234,211+i*25,542,24,12,rgb(227,255,251),rgb(72,117,171),1);
    label(dc,bt_owner_names[i],242,211+i*25,400,24,17,rgb(29,61,99),0);
    label(dc,bt_owner_connection==1&&bt_owner_selected==i?L("Connected"):L("Connect"),653,211+i*25,120,24,16,rgb(29,61,99),0);
   }
   label(dc,bt_owner_thread?L("Reading / requesting phone state..."):!bt_owner_snapshot_ready?L("Live phone list unavailable; tap Refresh."):bt_owner_pairing?L("Pairing requested: select AZERA when it appears."):bt_owner_connection==1?L("Factory reports a connected phone."):L("Choose a saved phone, or Add phone."),231,339,548,27,15,rgb(72,117,171),0);
   if(bt_owner_snapshot_ready&&bt_owner_pairing&&bt_owner_has_pin){
    U32 pin=bt_owner_pin;out=controller_copy(text,L("Pairing PIN: "));out[0]=(W)('0'+pin/1000);out[1]=(W)('0'+pin/100%10);out[2]=(W)('0'+pin/10%10);out[3]=(W)('0'+pin%10);out[4]=0;
    label(dc,text,231,370,548,30,17,rgb(29,61,99),0);
   }else label(dc,bluetooth_request_text(),231,370,548,30,15,rgb(29,61,99),0);
  }else{
  bluetooth_menu_button(dc,L("Add phone"),232,168,170,0);
  bluetooth_menu_button(dc,L("Cancel pairing"),417,168,170,0);
  bluetooth_menu_button(dc,L("Refresh"),658,168,122,1);
  for(i=0;i<bt_saved_count;i++){shape(dc,1,234,211+i*25,542,24,12,rgb(227,255,251),rgb(72,117,171),1);label(dc,bt_saved_names[i],242,211+i*25,526,24,17,rgb(29,61,99),0);}
  label(dc,bt_saved_status,231,339,548,27,15,rgb(72,117,171),0);
  label(dc,L("Bluetooth service unavailable. Pairing controls are not ready."),231,374,548,25,15,rgb(29,61,99),0);
  }
 }else if(bt_menu_page==2){int row,col;static const W*keys[12]={L("1"),L("2"),L("3"),L("4"),L("5"),L("6"),L("7"),L("8"),L("9"),L("*"),L("0"),L("#")};
  label(dc,bt_dial_display[0]?bt_dial_display:L("Enter phone number"),232,166,548,28,20,rgb(29,61,99),0);
  label(dc,bluetooth_call_text(),232,195,548,24,17,rgb(72,117,171),0);
  for(row=0;row<4;row++)for(col=0;col<3;col++)bluetooth_menu_button(dc,keys[row*3+col],232+col*82,225+row*38,76,bt_owner_available&&!bt_owner_thread);
  bluetooth_menu_button(dc,L("Call"),493,225,136,bt_call_ready&&bt_call_state==255&&!bt_owner_thread);
  bluetooth_menu_button(dc,L("Answer"),642,225,138,bt_call_ready&&(bt_call_state==4||bt_call_state==5)&&!bt_owner_thread);
  bluetooth_menu_button(dc,L("Hang up"),493,263,136,bt_call_ready&&bt_call_state!=255&&!bt_owner_thread);
  bluetooth_menu_button(dc,L("Contacts"),642,263,138,bt_owner_available&&!bt_owner_thread);
  bluetooth_menu_button(dc,bt_call_mic?L("Unmute"):L("Mute"),493,301,136,bt_call_ready&&bt_call_state==0&&!bt_owner_thread);
  bluetooth_menu_button(dc,L("Audio transfer"),642,301,138,bt_call_ready&&bt_call_state==0&&!bt_owner_thread);
  bluetooth_menu_button(dc,L("Delete"),493,339,136,!bt_owner_thread);
  bluetooth_menu_button(dc,L("+"),642,339,138,!bt_owner_thread);
  label(dc,bluetooth_request_text(),231,378,548,25,14,rgb(29,61,99),0);
 }else if(bt_menu_page==3){int i;
  bluetooth_menu_button(dc,L("Previous"),232,166,150,!bt_owner_thread&&bt_contacts_page>0);
  bluetooth_menu_button(dc,L("Next"),392,166,130,!bt_owner_thread&&bt_contacts_ready&&bt_contacts_more);
  bluetooth_menu_button(dc,L("Refresh"),532,166,120,!bt_owner_thread);
  bluetooth_menu_button(dc,L("Dialer"),662,166,118,1);
  if(bt_contacts_ready)for(i=0;i<bt_contacts_count;i++){
   label(dc,bt_contacts_names[i],232,208+i*39,286,36,16,rgb(29,61,99),0);
   bluetooth_menu_button(dc,bt_contacts_kind?L("Select"):L("Mobile"),524,208+i*39,82,bt_contacts_numbers[i][0][0]&&!bt_owner_thread);
   bluetooth_menu_button(dc,L("Home"),611,208+i*39,82,bt_contacts_numbers[i][1][0]&&!bt_owner_thread);
   bluetooth_menu_button(dc,L("Work"),698,208+i*39,82,bt_contacts_numbers[i][2][0]&&!bt_owner_thread);
  }

  {static const W*names[4]={L("Contacts"),L("Outgoing"),L("Received"),L("Missed")};for(i=0;i<4;i++)bluetooth_menu_button(dc,names[i],232+i*138,370,130,!bt_owner_thread&&bt_contacts_kind!=(U32)i);}
  if(!bt_contacts_ready||!bt_contacts_count)label(dc,bt_owner_thread?L("Reading saved list..."):bt_contacts_ready?L("No saved entries for this phone."):bluetooth_request_text(),232,208,548,120,17,rgb(29,61,99),0);
 }else{
  out=controller_copy(text,L("Module: "));controller_copy(out,bt_module_status==1?L("available"):bt_music_status==1?L("music connected; module flag not reported"):bt_module_status==0?L("not reported"):L("unknown"));
  label(dc,text,231,171,548,25,18,rgb(29,61,99),0);
  out=controller_copy(text,L("OEM music state: "));out=controller_signed_number(out,bt_music_status);out=controller_copy(out,L("    Audio authority: "));controller_signed_number(out,bt_sound_authority);
  label(dc,text,231,207,548,25,18,rgb(29,61,99),0);
  label(dc,idle?L("Factory call / voice state: idle"):L("Factory call / voice state: busy or unknown"),231,243,548,25,18,rgb(29,61,99),0);
  label(dc,L("Speaker playback requires confirmation on the car."),231,279,548,25,17,rgb(72,117,171),0);
  bluetooth_menu_button(dc,L("Save BT report"),232,313,240,1);
  label(dc,L("Logs continue after Return"),480,315,300,32,16,rgb(72,117,171),0);
  label(dc,L("Car audio confirmation is still required."),231,355,548,30,17,rgb(72,117,171),0);
 }
}
static int bluetooth_menu_tap(int x,int y){
 if(!bt_menu_open)return 0;
 if(x<218||x>=792||y<78||y>=409)return 1;
 if(x>=696&&y>=84&&y<122){bt_menu_open=0;logline(L("Bluetooth menu Back; audio routing preserved."));return 1;}
 if(y>=124&&y<162){if(x>=232&&x<362)bt_menu_page=0;else if(x>=370&&x<500){bt_menu_page=1;if(bt_owner_available)bluetooth_owner_phones_refresh();else bluetooth_saved_refresh();}else if(x>=508&&x<638){bt_menu_page=2;bt_call_at=0;}else if(x>=646&&x<780)bt_menu_page=4;return 1;}
 if(bt_menu_page==2){
  if(x>=232&&x<478&&y>=225&&y<377){static const unsigned char keys[12]="123456789*0#";int row=(y-225)/38,col=(x-232)/82;if(col<3)bluetooth_dial_key(keys[row*3+col]);return 1;}
  if(y>=225&&y<263){if(x>=493&&x<629)bluetooth_owner_call(AB_DIAL,0);else if(x>=642&&x<780)bluetooth_owner_call(AB_ANSWER,0);return 1;}
  if(y>=263&&y<301){if(x>=493&&x<629)bluetooth_owner_call(AB_HANGUP,0);else if(x>=642&&x<780&&!bt_owner_thread&&bt_owner_available){bt_menu_page=3;bt_contacts_kind=0;bt_contacts_page=0;bt_contacts_ready=0;bluetooth_owner_start(BT_OWNER_CONTACTS);}return 1;}
  if(y>=301&&y<339){if(x>=493&&x<629)bluetooth_owner_call(AB_MIC,!bt_call_mic);else if(x>=642&&x<780)bluetooth_owner_call(AB_TRANSFER,bt_call_audio==0?1:0);return 1;}
  if(y>=339&&y<377){if(x>=493&&x<629)bluetooth_dial_key(8);else if(x>=642&&x<780)bluetooth_dial_key('+');return 1;}
 }
 if(bt_menu_page==3){
  if(y>=370&&y<408&&x>=232&&x<780&&!bt_owner_thread&&bt_owner_available){U32 kind=(U32)(x-232)/138;if(kind<4){bt_contacts_kind=kind;bt_contacts_page=0;bt_contacts_ready=0;bluetooth_owner_start(BT_OWNER_CONTACTS);}return 1;}
  if(y>=166&&y<204){if(x>=662){bt_menu_page=2;bt_call_at=0;}else if(!bt_owner_thread&&bt_owner_available){if(x>=232&&x<382&&bt_contacts_page)bt_contacts_page--;else if(x>=392&&x<522&&bt_contacts_more)bt_contacts_page++;else if(x<532||x>=652)return 1;bt_contacts_ready=0;bluetooth_owner_start(BT_OWNER_CONTACTS);}return 1;}
  if(y>=208&&y<364&&x>=524&&x<780){int row=(y-208)/39,kind=(x-524)/87;if(kind<3)bluetooth_contact_choose(row,kind);return 1;}
 }
 if(bt_menu_page==1&&bt_owner_available){
  if(y>=168&&y<206){if(x>=658&&x<780)bluetooth_owner_phones_refresh();else if(x>=232&&x<402&&bt_owner_snapshot_ready&&bt_owner_connection!=1&&bt_owner_count<5&&!bt_owner_pairing)bluetooth_owner_manage(AB_DISCOVERABLE,0);else if(x>=417&&x<587&&bt_owner_snapshot_ready&&bt_owner_pairing)bluetooth_owner_manage(AB_CANCEL_DISCOVERABLE,0);return 1;}
  if(x>=650&&x<780&&y>=211&&y<336){int i=(y-211)/25;
   if(bt_owner_snapshot_ready&&i<bt_owner_count)bluetooth_owner_manage(AB_CONNECT_SAVED,(bt_owner_id[i]<<3)|(U32)i);
   return 1;
  }
 }
 if(bt_menu_page==1&&x>=658&&x<780&&y>=168&&y<206){bluetooth_saved_refresh();return 1;}
 if(bt_menu_page==4&&x>=232&&x<472&&y>=313&&y<351){bt_diag_mark_report();return 1;}
 if(bt_menu_page==0&&y>=310&&y<348){
  bluetooth_poll();
  if(x>=232&&x<402)bluetooth_owner_play(0);
  else if(x>=417&&x<587)bluetooth_owner_play(1);
  else if(x>=602&&x<780&&bt_owner_available&&!bt_owner_thread&&bluetooth_source_active()&&bluetooth_route_idle()){bt_owner_argument=0;bluetooth_owner_start(AB_STOP);}
  controller_status=bluetooth_request_text();notice_until=GetTickCount()+3800;return 1;
 }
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

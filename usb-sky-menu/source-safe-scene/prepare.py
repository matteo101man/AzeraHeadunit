from pathlib import Path
import shutil,subprocess,sys,re,zlib
import argparse
parser=argparse.ArgumentParser();parser.add_argument('--output-dir');options=parser.parse_args()
SRC=Path(__file__).resolve().parent;ROOT=SRC.parents[1]
loader=SRC.parent/'source-safe-loader';out=SRC.parent/'AzeraSafeMenu-v1'
if options.output_dir:out=Path(options.output_dir).resolve();out.mkdir(parents=True,exist_ok=True)
for name in ['voice-shared.h','voice-bridge.c']:shutil.copyfile(loader/name,SRC/name)
s=(SRC.parent/'source-v10/plugin.c').read_text(encoding='utf-8')
# Replace only this release's Bluetooth selection; retain original transport.
a=s.index('/* Bluetooth lives');b=s.index('static void wifi_launch(',a)
bt=s[a:b].replace('bluetooth_init(void)','bluetooth_init_cache(void)').replace('bluetooth_poll(void)','bluetooth_poll_cache(void)').replace('bluetooth_poll();','bluetooth_poll_cache();').replace('bluetooth_select_source(void)','bluetooth_select_source_legacy(void)')
bt=bt.replace('BTCOPYDATA copy;H target;\n bluetooth_poll_cache();\n if(!bluetooth_connected()){','BTCOPYDATA copy;H target;\n logline(next?L("BTDIAG next user request C9 02 52 01"):L("BTDIAG previous user request C9 02 52 00"));bluetooth_poll_cache();\n if(!bluetooth_connected()){')
bt=bt.replace('request not sent.");return;','request not sent.");logline(bt_request_status);return;')
bt=bt.replace('requested; check Hyundai / phone.");\n}', 'requested; check Hyundai / phone.");logline(bt_request_status);\n}')
# Preserve factory skip packets; separate delivery from song-change success.
bt=bt.replace('BTCOPYDATA copy;H target;\n logline(next?', 'BTCOPYDATA copy;H target;int delivered;U32 sent_at,pid=0;\n logline(next?',1)
needle=' packet[3]=next?1:0;copy.identifier=0;copy.size=4;copy.data=packet;'
assert needle in bt
bt=bt.replace(needle,''' if(!bluetooth_source_active()){bt_request_status=L("Select Bluetooth music first.");logline(bt_request_status);return;}
 if(!bluetooth_route_idle()){bt_request_status=L("Bluetooth controls unavailable during voice/call.");logline(bt_request_status);return;}
 packet[3]=next?1:0;copy.identifier=0;copy.size=4;copy.data=packet;''',1)
a_bt=bt.index('static void bluetooth_transport(');b_bt=bt.index('static void bluetooth_previous(',a_bt)
transport=bt[a_bt:b_bt].replace(' bt_sendmessage(target,0x4a,0,(U32)&copy);', ''' GetWindowThreadProcessId(target,&pid);sent_at=GetTickCount();delivered=bt_sendmessage(target,0x4a,0,(U32)&copy);
 {W text[180],*out=controller_copy(text,L("BT skip delivery: target_pid="));out=controller_number(out,pid);out=controller_copy(out,L(" send_return="));out=controller_signed_number(out,delivered);out=controller_copy(out,L(" elapsed_ms="));out=controller_number(out,GetTickCount()-sent_at);controller_copy(out,L("; song change unacknowledged."));logline(text);}''')
transport=transport.replace('Bluetooth next requested; check Hyundai / phone.','Next track requested.').replace('Bluetooth previous requested; check Hyundai / phone.','Previous track requested.')
bt=bt[:a_bt]+transport+bt[b_bt:]
bt='static int bluetooth_route_idle(void);\n'+bt
s=s[:a]+(SRC/'oem-status-observer.c').read_text(encoding='utf-8')+'\n'+bt+(SRC/'bluetooth-routing.c').read_text(encoding='utf-8')+'\n'+s[b:]
s=s.replace('earcon_observe(message->msg,message->lp);','controller_observe(message->msg,message->lp);bluetooth_route_observe(message->msg,message->lp);earcon_observe(message->msg,message->lp);')
s=s.replace('earcon_close();beat_close();release_surface();','bluetooth_route_close();earcon_close();beat_close();release_surface();')
s=s.replace('controller_poll();bluetooth_poll();\n', 'controller_poll();bluetooth_poll();if(bt_route_pending||bt_route_changed){controller_status=bluetooth_request_text();notice_until=GetTickCount()+(bt_route_pending?1200:3800);bt_route_changed=0;}\n')
# Read-only current status from the existing factory protocol ring; leave all
# original dispatch and caches untouched.
s=s.replace('static void controller_init(void){', 'static void controller_observer_init(void);\nstatic void controller_observer_apply(void);\nstatic void controller_init(void){controller_observer_init();',1)
s=s.replace(' if(!controller_state_logged||oldsource', ' controller_observer_apply();\n if(!controller_state_logged||oldsource',1)
# The main installer handles removal of both exact known safe-loader versions.
a=s.index('static void controller_start_default(');b=s.index('static void controller_send(',a)
s=s[:a]+'''static void controller_start_default(void){
 if(controller_default_started)return;controller_default_started=1;controller_poll();
 if(!controller_basic_received){logline(L("Opening audio: status unknown; no blind audio/toggle request."));if(soundstatusrequest&&controller_transport())soundstatusrequest();return;}
 if(controller_mute==-1){logline(L("Opening audio: already unmuted; preserving audio/source."));return;}
 if((controller_mute==-2||controller_mute==-3||controller_mute==1)&&mutetoggle&&controller_transport()){
  mutetoggle();logline(L("Opening audio: known muted state; one unmute toggle requested."));if(soundstatusrequest)soundstatusrequest();
 }else logline(L("Opening audio: unsupported status or transport; no blind request."));
}
''' +s[b:]
# Stop/resume are state-aware mute controls, never repeated power requests.
needle=' controller_poll();\n if(index>=2'
assert needle in s
s=s.replace(needle,''' controller_poll();
 if(index==0||index==1){int muted=controller_mute==-2||controller_mute==-3||controller_mute==1;
  if(!controller_basic_received||(controller_mute!=-1&&!muted)){controller_status=L("Audio state unknown; request not sent.");logline(controller_status);return;}
  if(muted==(index==1)){controller_status=index?L("Audio already muted."):L("Audio already unmuted.");logline(controller_status);return;}
  command=mutetoggle;
 }
 if(index>=2''',1)
# A source shot is transient. Prefer the verified media main-frame owner;
# an owned popup stays above that owner's OEM window without global topmost.
s=s.replace('0x50000000,0,0,800,480,owner,0,instance,0','0x90000000,0,0,800,480,owner,0,instance,0')
needle=' app=CreateWindowExW(0,L("AzeraMenuAppWindow")'
assert needle in s
s=s.replace(needle,'''#ifndef AZERA_STANDALONE
 {H core=GetModuleHandleW(L("osapi.dll"));H(*getframe)(void);RECT r;U32 pid=0;GetWindowThreadProcessId(parent,&pid);
  if(core){getframe=(void*)GetProcAddressW(core,L("osGetMainFrameWnd"));if(getframe){H main=getframe();if(usable(main,&r,pid)&&r.right-r.left>=800&&r.bottom-r.top>=480){owner=main;logline(L("Homebrew popup uses verified media main-frame owner."));}}}
 }
#endif
 app=CreateWindowExW(0,L("AzeraMenuAppWindow")''',1)
s=s.replace('if(m==0x10){DestroyWindow(h);return 0;}', 'if(m==0x10){logline(L("Homebrew close: WM_CLOSE from window system."));DestroyWindow(h);return 0;}')
s=s.replace('if(m==2){if(timer)', 'if(m==6){logline(w?L("Homebrew window activated."):L("Homebrew window deactivated; OEM foreground changed."));}\n if(m==2){logline(L("Homebrew window destroyed; private voice/mic closing."));if(timer)')
s=s.replace('if(x>=610&&x<790&&y>=418&&y<452){DestroyWindow(h);','if(x>=610&&x<790&&y>=418&&y<452){logline(L("Homebrew close: Return tapped."));DestroyWindow(h);')
s=s.replace('else if(w==27){DestroyWindow(h);','else if(w==27){logline(L("Homebrew close: Escape pressed."));DestroyWindow(h);')
needle='if(!message||disabled||creating||(app&&IsWindow(app)))return 0;'
assert needle in s
s=s.replace(needle,'''if(app&&IsWindow(app)&&message){H front=GetForegroundWindow();U32 pid=0,other=0;RECT r;GetWindowThreadProcessId(app,&pid);GetWindowThreadProcessId(front,&other);
  if(front!=app&&pid&&other==pid&&entryshot(front,&r,pid)){logline(L("OEM radio/sound/clock shot foreground: restoring open Homebrew popup."));SetWindowPos(app,(H)0,0,0,0,0,0x43);}
 }if(!message||disabled||creating||(app&&IsWindow(app)))return 0;''')
# Cache the actual title when OEM station/source changes; animate the letters
# using the same outlined glyphs and wave as the former RADIO heading.
s=s.replace('backdrop,glyph[15],','backdrop,glyph[32],')
a=s.index('static void glyph_init(');b=s.index('static void scenery(',a)
s=s[:a]+'''static W glyph_title[64];static int glyph_count,glyph_width;
static void glyph_init(H dc){int i,j,n=0;W title[64],*out;const W*text;static const int dx[4]={-3,3,0,0},dy[4]={0,0,-3,3};
 out=controller_copy(title,controller_source_text());
 if((controller_active_source==0||controller_active_source==1)&&controller_frequency>0){out=controller_copy(out,L(" "));controller_copy(out,controller_frequency_text());}
 if(same(title,glyph_title))return;
 for(i=0;i<32;i++)cache_free(&glyph[i]);controller_copy(glyph_title,title);
 while(title[n]&&n<31)n++;glyph_count=n;glyph_width=n?578/n:86;if(glyph_width>86)glyph_width=86;
 for(i=0;i<n;i++){CACHE*c=&glyph[i];W letter[2]={title[i],0};int size=glyph_width*3/2;if(size>92)size=92;
  if(!cache_create(c,dc,glyph_width,128))continue;
  shape(c->dc,0,0,0,glyph_width,128,0,rgb(160,212,234),0,0);label(c->dc,letter,3,4,glyph_width,120,size,rgb(99,164,192),1);
  for(j=0;j<4;j++)label(c->dc,letter,dx[j],dy[j],glyph_width,120,size,rgb(23,111,183),1);
  label(c->dc,letter,0,0,glyph_width,120,size,rgb(255,254,239),1);
 }
}
''' +s[b:]
old='if(!reply_active)for(i=0;i<5;i++){int k=wave[(frame+i*3)&31]<-10?0:wave[(frame+i*3)&31]>10?2:1,x=250+i*91,y=91+wobble(frame+i*3,5);CACHE*c=&glyph[i*3+k];if(c->dc)BitBlt(dc,x,y,92,128,c->dc,0,0,0x00cc0020);}'
assert old in s
s=s.replace(old,'glyph_init(dc);if(!reply_active)for(i=0;i<glyph_count;i++){int x=218+(578-glyph_count*glyph_width)/2+i*glyph_width,y=91+wobble(frame+i*3,5);CACHE*c=&glyph[i];if(c->dc)BitBlt(dc,x,y,glyph_width,128,c->dc,0,0,0x00cc0020);}')
s=s.replace('if(!reply_active){shape(dc,1,218,204,578,36,20,rgb(227,255,251),rgb(72,117,171),1);label(dc,controller_frequency_text(),225,205,564,34,20,rgb(29,61,99),0);}','/* Station frequency is now the animated title above KK. */')
s=s.replace('for(i=0;i<15;i++)cache_free(&glyph[i]);','for(i=0;i<32;i++)cache_free(&glyph[i]);glyph_title[0]=0;glyph_count=0;')
s=s.replace('/* Ambient microphone energy/onset estimate', '#include "voice-bridge.c"\n/* Ambient microphone energy/onset estimate',1)
s=s.replace('beat_analyze(beat_samples[i],h->recorded/2,now);','voice_push(beat_samples[i],h->recorded/2);beat_analyze(beat_samples[i],h->recorded/2,now);')
s=s.replace('beat_bob=beat_available()?beat_level()/2:0;', 'voice_poll(GetTickCount(),beat_available());beat_bob=beat_available()?beat_level()/2:0;')
s=s.replace('earcon_close();beat_close();release_surface();', 'voice_close();earcon_close();beat_close();release_surface();')
s=s.replace('if(why==0){ce_close_process();earcon_close();beat_close();}', 'if(why==0){voice_close();ce_close_process();earcon_close();beat_close();}')
s=s.replace('beat_init();\n#endif', 'beat_init();voice_open();\n#endif')
s=s.replace('Voice detection: unavailable; private Nuance initialization pending; no wake listener active.', 'Voice detection enabled: private listener starts only with Homebrew; exact wake and armed commands only.')
s=s.replace('\\\\DiskB\\\\AzeraSkyMenu-v10\\\\AzeraWifiCheck.exe','\\\\DiskB\\\\AzeraSafeMenu-v1\\\\AzeraWifiCheck.exe')
s=s.replace('Wi-Fi helper missing: keep v5 folder on USB.', 'Wi-Fi helper missing: keep the safe menu folder on USB.')
old='static void kk_wake_reply(void){reply_started=GetTickCount();reply_active=1;gaze_target_x=gaze_target_y=0;gaze_started=reply_started;}'
new='''static int reply_listening;static U32 reply_variant;static const W*reply_text=L("Yes?");
static const W*replies[5]={L("Yes?"),L("How can I help you?"),L("My name's not Jarvis, but.. okay.."),L("You rang?"),L("I'm listening.")};
static void kk_wake_reply(int listening){reply_started=GetTickCount();reply_active=1;reply_listening=listening;reply_text=replies[reply_variant++%5];gaze_target_x=gaze_target_y=0;gaze_started=reply_started;}
static void kk_command_reply(void){reply_started=GetTickCount();reply_active=1;reply_listening=0;reply_text=L("Okay. Request sent!");}
static int reply_accepts_tap(void){U32 age=GetTickCount()-reply_started;return reply_active&&reply_listening&&age>=180&&age<10000;}
'''
assert old in s;s=s.replace(old,new)
s=s.replace('kk_wake_reply();','kk_wake_reply(0);')
start=s.index('static void reply_bubble(');end=s.index('static void scene(',start)
s=s[:start]+'''static void reply_bubble(H dc){U32 age=GetTickCount()-reply_started;int count,i,y,n=0;W text[96];POINT tail[3];
 static const W*commands[6]={L("Stop music"),L("Resume music"),L("Volume up"),L("Volume down"),L("Next"),L("Previous")};
 if(!reply_active)return;if(age>=(reply_listening?10000u:3800u)){reply_active=reply_listening=0;return;}
 y=83+(age<180?(int)(180-age)*(int)(180-age)/1800:0);
 shape(dc,1,222,y+5,574,154,30,rgb(110,160,197),rgb(110,160,197),1);
 tail[0]=(POINT){498,y+150};tail[1]=(POINT){530,y+150};tail[2]=(POINT){516,y+178};icon_poly(dc,tail,3,rgb(72,117,171));
 shape(dc,1,218,y,574,154,30,rgb(255,253,230),rgb(72,117,171),3);
 tail[0]=(POINT){504,y+150};tail[1]=(POINT){524,y+150};tail[2]=(POINT){516,y+170};icon_poly(dc,tail,3,rgb(255,253,230));
 while(reply_text[n]&&n<95)n++;count=age<120?0:1+(int)(age-120)/45;if(count>n)count=n;
 for(i=0;i<count;i++)text[i]=reply_text[i];text[count]=0;
 label(dc,text,233,y+6,544,57,22,rgb(29,61,99),0);
 if(reply_listening){label(dc,L("Listening... say or tap a command"),231,y+60,547,20,14,rgb(72,117,171),0);
  for(i=0;i<6;i++){int x=230+(i%3)*185,yy=y+84+(i/3)*31;
   shape(dc,1,x,yy,176,28,18,rgb(216,243,249),rgb(72,117,171),1);label(dc,commands[i],x,yy,176,28,16,rgb(29,61,99),0);}
 }else label(dc,L("K.K."),231,y+112,547,24,16,rgb(72,117,171),0);
}
''' +s[end:]
s=s.replace('if(reply_active&&(U32)(GetTickCount()-reply_started)>=3800)reply_active=0;', 'if(reply_active&&(U32)(GetTickCount()-reply_started)>=(reply_listening?10000u:3800u))reply_active=reply_listening=0;')
# Tap chips are usable during the recognized wake attention window.
needle='if(x>=435&&x<588&&y>=228&&y<370)'
assert needle in s
s=s.replace(needle,'''if(reply_accepts_tap()&&x>=230&&x<776&&y>=167&&y<226){int col=(x-230)/185,row=(y-167)/31;if(col<3&&row<2&&(x-230)%185<176&&(y-167)%31<28){voice_execute_command((U32)(row*3+col+1));InvalidateRect(h,0,0);return 0;}}
 if(x>=435&&x<588&&y>=228&&y<370)''')
# CE WriteFile requires DWORD-aligned buffers on this device.
bridge=ROOT/'analysis/prototypes/bt-owner-bridge'
shutil.copyfile(bridge/'protocol.h',SRC/'bluetooth-owner-protocol.h')
menu=(SRC/'bluetooth-diagnostics.c').read_text(encoding='utf-8')+'\n'+(SRC/'bluetooth-owner-client.c').read_text(encoding='utf-8')+'\n'+(SRC/'bluetooth-menu.c').read_text(encoding='utf-8')
s=s.replace('static void scene(H dc){',menu+'\nstatic void scene(H dc){',1)
s=s.replace('controller_poll();bluetooth_poll();if(bt_route_pending||bt_route_changed)', 'bluetooth_menu_poll();controller_poll();bluetooth_poll();if(bt_route_pending||bt_route_changed)',1)
s=s.replace('bluetooth_init_cache();bt_route_pending=bt_route_changed=bt_route_logged=0;', 'bluetooth_init_cache();bt_route_pending=bt_route_changed=bt_route_logged=0;bt_request_status=L("Choose Use Bluetooth to request phone music.");',1)
s=s.replace('reply_bubble(dc);ripple(dc);','if(!reply_active)bluetooth_menu_draw(dc);reply_bubble(dc);ripple(dc);',1)
needle=' if(x>=435&&x<588&&y>=228&&y<370)'
assert needle in s
s=s.replace(needle,''' if(!reply_active&&bluetooth_menu_tap(x,y)){look_at(x,y);selection_sound(bt_menu_page);InvalidateRect(h,0,0);return 0;}
 if(x>=218&&x<598&&y>=18&&y<46){bluetooth_menu_show();InvalidateRect(h,0,0);return 0;}
'''+needle,1)
s=s.replace('if(i==3){bluetooth_select_source();controller_status=bluetooth_request_text();}else controller_source(i);',
 'if(i==3){bluetooth_menu_show();bluetooth_select_source();controller_status=bluetooth_request_text();}else{bt_menu_open=0;controller_source(i);}',1)
s=s.replace('if(selected==3){bluetooth_select_source();controller_status=bluetooth_request_text();}else controller_source(selected);',
 'if(selected==3){bluetooth_menu_show();bluetooth_select_source();controller_status=bluetooth_request_text();}else{bt_menu_open=0;controller_source(selected);}',1)
s=s.replace('else if(w==27){logline', 'else if(w==27){if(bt_menu_open){bt_menu_open=0;InvalidateRect(h,0,0);return 0;}logline',1)
s=s.replace('controller_init();controller_default_started=0;', 'bt_menu_open=bt_menu_page=0;controller_init();controller_default_started=0;',1)
s=s.replace('bluetooth_init();bluetooth_poll();frame=0;', 'bluetooth_init();bluetooth_poll();bt_diag_start();frame=0;',1)
s=s.replace('selected=controller_active_source;if(selected==3&&!bluetooth_source_active())selected=-1;', 'selected=bt_menu_open?3:controller_active_source;if(!bt_menu_open&&selected==3&&!bluetooth_source_active())selected=-1;')
s=s.replace('if(m==0x202){int x=(int)(l&65535),y=(int)(l>>16),i;tap_feedback(x,y);', 'if(m==0x202){int x=(int)(l&65535),y=(int)(l>>16),i;W trace[100],*out=controller_copy(trace,L("BTDIAG tap x="));out=controller_number(out,x);out=controller_copy(out,L(" y="));out=controller_number(out,y);out=controller_copy(out,L(" menu="));out=controller_signed_number(out,bt_menu_open?bt_menu_page:-1);controller_copy(out,L(" (screen tap only)"));logline(trace);tap_feedback(x,y);',1)
s=s.replace('control_icon(dc,218,286,0,bluetooth_connected());control_icon(dc,632,286,1,bluetooth_connected());', 'control_icon(dc,218,286,0,bluetooth_source_active());control_icon(dc,632,286,1,bluetooth_source_active());')
s=s.replace('170,bluetooth_connected()&&idle)', '170,bluetooth_source_active()&&idle)')
# Runtime logging never waits on USB on Media's UI thread.
a=s.index('static void logline(');b=s.index('volatile U32 menu_app_version',a)
s=s[:a]+'extern U32 GetTickCount(void);\n#include "runtime-log.c"\n'+s[b:]
s=s.replace('static H logh=(H)0xffffffffu;static U32 triedlog;','static U32 triedlog;')
s=s.replace('if(why==0&&logh!=(H)0xffffffffu){CloseHandle(logh);logh=(H)0xffffffffu;}', 'if(why==0)runtime_log_detach();')
# Decode observations on the existing callback, then queue a coalesced refresh
# behind normal OEM dispatch. The120ms timer is only a fallback.
s=s.replace('extern H FindWindowW(', 'extern int PostMessageW(H,U32,U32,U32);\nextern H FindWindowW(',1)
s=s.replace('/* Read-only observer of original Media', 'static void status_update_schedule(void);\n/* Read-only observer of original Media',1)
a=s.index('if(GetTickCount()-status_polled>=240){');b=s.index('}frame=(GetTickCount()-started)/40;',a)
s=s[:a]+'homebrew_foreground_sync();if(GetTickCount()-status_polled>=120)status_update();'+s[b+1:]
a=s.index('static int appproc(')
s=s[:a]+'#include "status-refresh.c"\n'+s[a:]
s=s.replace('if(m==0x14)return 1;', 'if(m==0x14)return 1;\n if(m==0x8053){status_update();InvalidateRect(h,0,0);return 0;}',1)
s=s.replace('controller_observe(message->msg,message->lp);bluetooth_route_observe', 'controller_observe(message->msg,message->lp);if(message->msg==0xb003||message->msg==0x4a)status_update_schedule();bluetooth_route_observe',1)
s=s.replace('status_polled=gaze_clock;', 'status_polled=gaze_clock;status_queued=status_events=0;',1)
# Connected background phone music does not replace radio seek controls.
s=s.replace('if(bluetooth_connected()){if(x>=632)', 'if(bluetooth_source_active()){if(x>=632)')
s=s.replace('if(bluetooth_connected()){if(w==37)', 'if(bluetooth_source_active()){if(w==37)')
(SRC/'plugin.c').write_text(s,encoding='utf-8')
builder=(SRC.parent/'source-v10/build-plugin.py').read_text(encoding='utf-8')
builder=re.sub(r'^SRC=Path\(.+\)$','SRC=Path(__file__).resolve().parent',builder,flags=re.M)
builder=re.sub(r'^OUT=Path\(.+?;OUT.mkdir\(exist_ok=True\)$',"OUT=SRC.parent/'AzeraSafeMenu-v1';OUT.mkdir(exist_ok=True)",builder,flags=re.M)
builder=builder.replace("exe=OUT/'MatMessage.dll'","exe=OUT/'AzeraScene.dll'").replace('v10-plugin-build-validation','safe-scene-build-validation')
builder=builder.replace('import re, struct, subprocess, sys, hashlib, json','import re, struct, subprocess, sys, hashlib, json\nimport argparse\nparser=argparse.ArgumentParser();parser.add_argument("--output-dir");options=parser.parse_args()')
builder=builder.replace("OUT=SRC.parent/'AzeraSafeMenu-v1';OUT.mkdir(exist_ok=True)","OUT=Path(options.output_dir).resolve() if options.output_dir else SRC.parent/'AzeraSafeMenu-v1';OUT.mkdir(parents=True,exist_ok=True)")
builder=builder.replace("(SRC.parent/'safe-scene-build-validation.json')","(OUT/'build-validation.json' if options.output_dir else SRC.parent/'safe-scene-build-validation.json')")
(SRC/'build-plugin.py').write_text(builder,encoding='utf-8')
command=[sys.executable,str(SRC/'build-plugin.py')]
if options.output_dir:command+=['--output-dir',str(out)]
subprocess.run(command,check=True)
shutil.copyfile(SRC/'build/collector.elf',SRC/'build/plugin-symbols.elf')
shutil.copyfile(out/'AzeraScene.dll',SRC/'build/plugin-test.dll')
data=(out/'AzeraScene.dll').read_bytes();identity=out/'scene-identity.h' if options.output_dir else loader/'scene-identity.h'
identity.write_text(f'#define SCENE_SIZE {len(data)}u\n#define SCENE_CRC 0x{zlib.crc32(data):08x}u\n',encoding='utf-8')
shutil.copyfile(ROOT/'analysis/prototypes/nuance-listener/build-output/AzeraVoice.exe',out/'AzeraVoice.exe')
shutil.copyfile(SRC.parent/'AzeraSkyMenu-v10/AzeraWifiCheck.exe',out/'AzeraWifiCheck.exe')
# Local standalone layout preview uses exactly the updated scene. It is not
# shipped as an alternative persistent startup hook or installed on the car.
original=(SRC.parent/'source/prepare.py').read_text(encoding='utf-8')
tail=original.split("tail=r'''",1)[1].split("'''",1)[0]
(SRC/'collector.c').write_text('#define AZERA_STANDALONE\n'+s.replace('0x90000000,0,0,800,480,owner,0,instance,0','0x90000000,0,0,800,480,0,0,instance,0')+tail,encoding='utf-8')
preview_builder=(SRC.parent/'source-v10/build.py').read_text(encoding='utf-8')
preview_builder=preview_builder.replace("OUT=SRC.parent/'AzeraSkyMenu-v10'","OUT=SRC/'preview';OUT.mkdir(exist_ok=True)").replace('v10-build-validation','safe-preview-build-validation')
(SRC/'build-preview.py').write_text(preview_builder,encoding='utf-8')
subprocess.run([sys.executable,str(SRC/'build-preview.py')],check=True)

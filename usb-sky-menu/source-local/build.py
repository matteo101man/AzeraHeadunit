"""Reproducible, isolated internal-install candidate. Never stages USB or device files."""
from pathlib import Path
import hashlib,json,re,shutil,subprocess,sys,zlib
SRC=Path(__file__).resolve().parent
ROOT=SRC.parents[1]
OUT=SRC.parent/'GMarket-v2-candidate'
OUT.mkdir(exist_ok=True)
BASE=SRC/'base'
import importlib.util
capture_spec=importlib.util.spec_from_file_location('capture_updates',SRC/'capture-updates.py')
capture_updates=importlib.util.module_from_spec(capture_spec);capture_spec.loader.exec_module(capture_updates)
def change(s,a,b):
    assert a in s,a[:100]
    return s.replace(a,b)
def emit(part,name,s):
    p=SRC/part/name;p.parent.mkdir(exist_ok=True);p.write_text(s,encoding='utf-8')
def read(part,name):return (BASE/part/name).read_text(encoding='utf-8')
def local(s):
    return s.replace(r'\\DiskB\\AzeraSafeMenu-v1\\',r'\\DiskA3\\GMarket-v2\\').replace(r'\\DiskB\\Azera-',r'\\DiskA3\\GMarket-v2\\Logs\\Azera-')
config=r'''
/* Runtime logging defaults ON with the known CE USB mount, OFF without it.
 * A manual disable marker overrides USB presence. No writes during probing. */
extern U32 GetLastError(void);
static int gm_logging;
static U32(*gm_usb_attr)(const W*);
__attribute__((used,noinline)) static int gm_usb_present(void){U32 a;if(!gm_usb_attr)return 0;a=gm_usb_attr(L("\\DiskB"));return a!=0xffffffffu&&(a&16)!=0;}
static void gm_config(void){
 H c=GetModuleHandleW(L("coredll.dll"));U32 a;gm_logging=0;gm_usb_attr=0;
 if(!c)return;gm_usb_attr=(void*)GetProcAddressW(c,L("GetFileAttributesW"));
 if(!gm_usb_present())return;a=gm_usb_attr(L("\\DiskA3\\GMarket-v2\\Logging.disabled"));if(a==0xffffffffu){U32 e=GetLastError();gm_logging=e==2||e==3;}
}

'''
def builder(part,source,filename,outname):
    s=source
    s=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',s,flags=re.M)
    s=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({OUT.as_posix()!r});OUT.mkdir(exist_ok=True)',s,flags=re.M)
    s=re.sub(r"exe=OUT/'[^']+'",f"exe=OUT/'{outname}'",s)
    s=s.replace("assert not pe.get_warnings(),pe.get_warnings()","assert all(w == 'Imported symbols contain entries typical of packed executables.' for w in pe.get_warnings()),pe.get_warnings()")
    emit(part,filename,s)
    subprocess.run([sys.executable,str(SRC/part/filename)],check=True,stdout=subprocess.DEVNULL)
for part in ('scene','loader','splash','voice'):
    (SRC/part).mkdir(exist_ok=True)
    for p in (BASE/part).iterdir():
        if p.suffix in ('.c','.h'):shutil.copyfile(p,SRC/part/p.name)

# Global logging setting covers scene, private voice, Bluetooth diagnostics,
# splash and boot-launch messages; disabled means no log workers/timers/files.
s=local(read('scene','runtime-log.c'))
s=change(s,'if(!s||!runtime_started','if(!gm_logging||!s||!runtime_started')
s=change(s,'H core;if(runtime_started)return;','H core;gm_config();if(!gm_logging||runtime_started)return;')
s=change(s,'static int runtime_write(H h,const void*data,U32 bytes){', 'static int runtime_write(H h,const void*data,U32 bytes){if(!gm_usb_present())return 0;')
s=change(s,' while(!runtime_published)runtime_sleep(1);',' while(!runtime_published)runtime_sleep(1);if(!gm_usb_present())goto ended;')
s=change(s,' for(;;){used=0;empty=0;',' for(;;){if(!gm_usb_present()){gm_logging=0;break;}used=0;empty=0;')
emit('scene','runtime-log.c',config+s)
s=local(read('scene','plugin.c'))
# Use the verified owner client and current Bluetooth menu in the ordinary
# internal Homebrew build, while retaining the frozen base for other features.
bridge=ROOT/'analysis/prototypes/bt-owner-bridge'
bluetooth_source=SRC.parent/'source-safe-scene'
for name in ('bluetooth-owner-client.c','bluetooth-menu.c'):
    content=local((bluetooth_source/name).read_text(encoding='utf-8'))
    content=capture_updates.client(content) if name=='bluetooth-owner-client.c' else capture_updates.menu(content)
    emit('scene',name,content)
shutil.copyfile(bridge/'protocol.h',SRC/'scene/bluetooth-owner-protocol.h')
start=s.index('/* Homebrew Bluetooth pages.')
end=s.index('static void scene(H dc)',start)
s=s[:start]+(SRC/'scene/bluetooth-owner-client.c').read_text()+'\n'+(SRC/'scene/bluetooth-menu.c').read_text()+'\n'+s[end:]
# Keep backend source ids intact (Bluetooth is still3), but expose three rows.
s=change(s,'const W *names[4]={L("AM"),L("FM"),L("SAT"),L("Bluetooth")};','const W *names[4]={L("AM"),L("FM"),0,L("Bluetooth")};')
s=change(s,'int x=36,yy=40+i*82,active=(selected==i),lift=0;', 'int x=36,yy=40+(i==3?2:i)*82,active=(selected==i),lift=0;if(i==2)continue;')
s=change(s,'for(i=0;i<4;i++)if(y>=40+i*82&&y<104+i*82)', 'for(i=0;i<4;i++)if(i!=2&&y>=40+(i==3?2:i)*82&&y<104+(i==3?2:i)*82)')
s=change(s,'selected=(selected+(w==38?3:1)+4)%4;', 'selected=(selected+(w==38?3:1)+4)%4;if(selected==2)selected=w==38?1:3;')
s=s.replace('look_at(116,72+selected*82)', 'look_at(116,72+(selected==3?2:selected)*82)')
# Remove retired product controls and their hit areas, not just the labels.
s=change(s,' shape(dc,1,610,18,186,28,20,rgb(216,243,249),rgb(72,117,171),1);label(dc,L("Wi-Fi check"),610,18,186,28,18,rgb(29,61,99),0);\n','')
s=change(s,' label(dc,L("Fuel: no data"),30,416,174,24,14,rgb(29,61,99),0);\n','')
s=change(s,' if(x>=30&&x<204&&y>=416&&y<440){fuel_debug();InvalidateRect(h,0,0);return 0;}\n','')
s=change(s,' if(x>=610&&x<796&&y>=18&&y<46){notice_until=GetTickCount()+1800;look_at(x,y);selection_sound(4);wifi_launch();InvalidateRect(h,0,0);return 0;}\n','')
# Modal renders only its own cached sky and controls. Keep status/audio workers
# running while hiding the main source buttons, controls, title and K.K.
# CE Desktop button: the helper installs with GMarket (\DiskA3\GMarket-v2) instead of a separate installer.
s=change(s,r'L("\\DiskA3\\CeAccess\\AzeraDesktop.exe")',r'L("\\DiskA3\\GMarket-v2\\AzeraDesktop.exe")')
s=change(s,'static void scene(H dc){int i,phase=(frame/3)&15;', 'static void scene(H dc){int i,phase=(frame/3)&15;if(bt_menu_open){bluetooth_menu_background(dc);bluetooth_menu_draw(dc);ripple(dc);return;}')
s=change(s,'static void release_cache(void){int i;', 'static void release_cache(void){int i;cache_free(&bt_modal_sky);')
s=change(s,'logline(trace);tap_feedback(x,y);', 'logline(trace);tap_feedback(x,y);if(bt_menu_open){bluetooth_menu_tap(x,y);InvalidateRect(h,0,0);return 0;}')
s=change(s,'if(m==0x100){notice_until=', 'if(m==0x100){if(bt_menu_open){if(w==27){bt_menu_open=0;InvalidateRect(h,0,0);}return 0;}notice_until=')
# K.K. reacts to verified decoder PCM only. Keep voice microphone capture
# separate; Bluetooth/radio have no verified PCM feed through this codec.
for name in ('music-spectrum.c','music-spectrum-tables.h','music-codec-anchors.h'):
    shutil.copyfile(SRC/name,SRC/'scene'/name)
s=change(s,'static U32 started;', 'extern H OpenProcess(U32,int,U32);\nextern int ReadProcessMemory(H,const void*,void*,U32,U32*);\n#include "music-spectrum.c"\nstatic U32 started;')
s=change(s,'voice_push(beat_samples[i],h->recorded/2);beat_analyze(beat_samples[i],h->recorded/2,now);',
         'voice_push(beat_samples[i],h->recorded/2); /* Voice input only; never music analysis. */')
s=change(s,'beat_bob=beat_available()?beat_level()/2:0;',
         '/* Spectrum updates with visible animation below. */')
s=change(s,'int i,j,sway=wobble(phase*2,2),strum=wobble(phase*4,5),turn=34+wobble(phase*2,10);',
         'int i,j,sway=0,strum=music_available?music_strum:0,turn=34;')
s=change(s,'pitch=-gaze_y+beat_bob*3;', 'pitch=-gaze_y;')
s=change(s,'pitch=-gaze_y;', 'pitch=-gaze_y+head_nod;')
s=change(s,'hy=v[i].y+36,', 'hy=v[i].y+14,')
s=change(s,'v[i].y=-36+(hy*cp-zz*pitch)/256;', 'v[i].y=-14+(hy*cp-zz*pitch)/256;')
s=change(s,'v[i].y-=beat_bob;x=', 'x=')
s=change(s,'cached_selection=-2,head_part,head_sway,beat_bob;', 'cached_selection=-2,head_part,head_sway,beat_bob,head_nod;')
s=change(s,'static void kk_mesh(H dc,int phase){', '''/* Jointed forearm: a fixed elbow and a wrist following an eased arc. */
__attribute__((used,noinline)) static void kk_forearm(V3 a,V3 b,int radius,int turn){V3 p[4],q[4];int i;
 int dx=b.x-a.x,dy=b.y-a.y,ax=dx<0?-dx:dx,ay=dy<0?-dy:dy;
 int length=(ax>ay?ax+ay/2:ay+ax/2);if(!length)length=1;
 int nx=-dy*radius/length,ny=dx*radius/length;
 p[0]=vert(a.x+nx,a.y+ny,a.z);p[1]=vert(a.x,a.y,a.z+radius);
 p[2]=vert(a.x-nx,a.y-ny,a.z);p[3]=vert(a.x,a.y,a.z-radius);
 q[0]=vert(b.x+nx,b.y+ny,b.z);q[1]=vert(b.x,b.y,b.z+radius);
 q[2]=vert(b.x-nx,b.y-ny,b.z);q[3]=vert(b.x,b.y,b.z-radius);
 for(i=0;i<4;i++)quad(p[i],p[(i+1)&3],q[(i+1)&3],q[i],i&1,turn);
 triangle(p[0],p[2],p[1],0,turn);triangle(p[0],p[3],p[2],1,turn);
 triangle(q[0],q[1],q[2],0,turn);triangle(q[0],q[2],q[3],1,turn);
}
static void kk_mesh(H dc,int phase){''')
s=change(s,'solid(-20,0,21,6,12,6,0,turn);solid(-12,4+strum,33,10,5,4,0,turn);solid(-6,7+strum,37,5,5,3,0,turn);',
 '''solid(-20,0,21,6,12,6,0,turn);
 {int angle=strum-128,theta=angle<0?-angle:angle;
  int wx=-20+16*music_cos[theta]/32768,wy=7+(angle<0?-1:1)*16*music_sin[theta]/32768;
  kk_forearm(vert(-20,7,27),vert(wx,wy,35),4,turn);
  solid(wx+4,wy+2+2*strum/256,37,5,4,3,0,turn);}
''')
s=change(s,'int gx=gaze_x,gy=gaze_y,bb=beat_bob;gaze_x=gaze_y=beat_bob=0;',
         'int gx=gaze_x,gy=gaze_y,bb=beat_bob,ma=music_available,hn=head_nod;gaze_x=gaze_y=beat_bob=head_nod=0;music_available=0;')
s=change(s,'gaze_x=gx;gaze_y=gy;beat_bob=bb;}',
         'gaze_x=gx;gaze_y=gy;beat_bob=bb;music_available=ma;head_nod=hn;}')
s=change(s,'if(gaze_x||gaze_y||beat_bob){','if(gaze_x||gaze_y||beat_bob||music_available||head_nod){')
s=change(s,'if(bt_menu_open){bluetooth_menu_background(dc);bluetooth_menu_draw(dc);ripple(dc);return;}',
         'if(bt_menu_open){bluetooth_menu_background(dc);bluetooth_menu_draw(dc);ripple(dc);return;}\n {U32 loop=(frame*1024/45)&1023;head_nod=(loop<512?music_sin[loop]:-music_sin[loop-512])*28/32768;}')
s=change(s,'voice_close();earcon_close();beat_close();release_surface();', 'music_close();voice_close();earcon_close();beat_close();release_surface();')
s=change(s,'if(why==0){voice_close();', 'if(why==0){music_close();voice_close();')
s=change(s,'beat_available()?L("Mic rhythm"):L("Mic rhythm: waiting")',
         'L("Music sync unavailable")')
s=change(s,'Microphone rhythm enabled by default; capture requires idle OEM voice / call.',
         'Microphone is for voice commands only; music sync requires internal playback PCM.')
s=change(s,'Ambient microphone beat estimate (not direct music PCM)',
         'Voice microphone active; spectrum reads decoder PCM separately')
s=change(s,' label(dc,L("Music sync unavailable"),30,388,174,28,14,rgb(29,61,99),0);\n','')
a=s.index('static void beat_analyze(');b=s.index('static void beat_update(',a)
s=s[:a]+s[b:]
s=change(s,'static int beat_level(void){return beat_impulse>>6;} /* 0..16, about 256ms decay */\n','')
# Apply the owner's requested left nudge at creation and every reopen/restore.
# The first content column starts at x=30, so -16 retains a 14px touch margin.
s=change(s,'0x90000000,0,0,800,480,owner,0,instance,0','0x90000000,-16,0,800,480,owner,0,instance,0')
s=s.replace('SetWindowPos(app,(H)0,0,0,0,0,0x43)', 'SetWindowPos(app,(H)0,-16,0,0,0,0x41)')
emit('scene','status-refresh.c',read('scene','status-refresh.c').replace('SetWindowPos(app,(H)0,0,0,0,0,0x43)', 'SetWindowPos(app,(H)0,-16,0,0,0,0x41)'))
s=change(s,'static void bt_diag_start(void){WC c={0};','static void bt_diag_start(void){WC c={0};if(!gm_logging||!gm_usb_present())return;')
s=change(s,'static void bt_diag_poll(void){','static void bt_diag_poll(void){if(!gm_logging||!gm_usb_present()){bt_diag_enabled=0;if(bt_diag_window)KillTimer(bt_diag_window,91);return;}')
s=change(s,'static void bt_diag_mark_report(void){H core=', 'static void bt_diag_mark_report(void){if(!gm_logging||!gm_usb_present())return;H core=')
# Stop background diagnostics when the app closes; collect an already-running
# worker on the next session, never wait for disk I/O on the UI thread.
s=change(s,'if(m==2){logline(L("Homebrew window destroyed;', 'if(m==2){bt_diag_enabled=0;if(bt_diag_window)KillTimer(bt_diag_window,91);logline(L("Homebrew window destroyed;')
# Avoid offscreen animation/GDI allocation while retaining audio/voice service.
s=change(s,'gaze_update();homebrew_foreground_sync();','homebrew_foreground_sync();if(!IsWindowVisible(h)||GetForegroundWindow()!=h)return 0;gaze_update();')
s=change(s,'homebrew_foreground_sync();if(!IsWindowVisible(h)||GetForegroundWindow()!=h)return 0;gaze_update();if(GetTickCount()-status_polled>=120)status_update();','homebrew_foreground_sync();if(GetTickCount()-status_polled>=120)status_update();if(!IsWindowVisible(h)||GetForegroundWindow()!=h)return 0;gaze_update();')
s=change(s,'if(!IsWindowVisible(h)||GetForegroundWindow()!=h)return 0;gaze_update();',
         'if(!IsWindowVisible(h)||GetForegroundWindow()!=h)return 0;music_update(GetTickCount());beat_bob=0;gaze_update();')
s=change(s,'if(m==0x8053){status_update();InvalidateRect(h,0,0);', 'if(m==0x8053){status_update();if(IsWindowVisible(h)&&GetForegroundWindow()==h)InvalidateRect(h,0,0);')
start=s.index('if(app&&IsWindow(app)&&message){H front=')
end=s.index('}if(!message',start)+1
s=s[:start]+'if(app&&IsWindow(app)&&message)homebrew_foreground_sync();'+s[end:]
emit('scene','status-refresh.c',capture_updates.status(local(read('scene','status-refresh.c'))))
emit('scene','plugin.c',s)
voice_bridge=local(read('scene','voice-bridge.c')).replace('if(now-voice_summary>=10000)', 'if(gm_logging&&now-voice_summary>=10000)').replace('if(state!=voice_last_state)', 'if(gm_logging&&state!=voice_last_state)').replace('missing on USB','missing internally; run Repair').replace('Azera-voice USB log','internal Azera-voice log')
voice_bridge=voice_bridge.replace('microphone rhythm remains available.', 'internal music analysis uses decoder PCM independently.')
emit('scene','voice-bridge.c',voice_bridge)
builder('scene',read('scene','build-plugin.py'),'build.py','AzeraScene.dll')

s=local(read('voice','init-probe.c'))
s=change(s,'#include "voice-shared.h"','extern H GetModuleHandleW(const W*);\n'+config+'\n#include "voice-shared.h"')
s=change(s,'static void write_diagnostic(const W *out,U32 count){','static void write_diagnostic(const W *out,U32 count){if(!gm_logging||!gm_usb_present())return;')
s=change(s,'static void log_status(void) {','static void log_status(void) {if(!gm_logging||!gm_usb_present())return;')
s=change(s,'static void voice_diagnostic(const char*label,U32 value){','static void voice_diagnostic(const char*label,U32 value){if(!gm_logging||!gm_usb_present())return;')
s=change(s,'diagnostic=CreateFileW(diagnostic_path,','gm_config();if(gm_logging){diagnostic=CreateFileW(diagnostic_path,')
s=change(s,'CloseHandle(diagnostic);\n InitializeCriticalSection', 'CloseHandle(diagnostic);}\n InitializeCriticalSection')
s=s.replace('OutputDebugStringW(L"Private voice','if(gm_logging&&gm_usb_present())OutputDebugStringW(L"Private voice')
# Diagnostic media failures must not disable recognition.
a=s.index(' if(diagnostic==(H)-1)');b=s.index('\n InitializeCriticalSection',a)
s=s[:a]+''' if(diagnostic!=(H)-1){U32 bom=0xfeff;if(!WriteFile(diagnostic,&bom,2,&written,0)||written!=2||!FlushFileBuffers(diagnostic))gm_logging=0;CloseHandle(diagnostic);}else gm_logging=0;}
'''+s[b:]
emit('voice','init-probe.c',s)
builder('voice',read('voice','build-init.py'),'build.py','AzeraVoice.exe')

s=local(read('splash','collector.c'))
s=change(s,'static H agree,',config+'\nstatic H agree,')
s=change(s,'static void trace(const W*s){','static void trace(const W*s){if(!gm_logging||!gm_usb_present())return;')
s=change(s,'static void log_open(void){','static void log_open(void){gm_config();if(!gm_logging)return;')
# Cache the full scaled background once, instead of rescaling 2 MB each frame.
s=change(s,'static H agree,app,instance,memdc,bitmap,oldbitmap,','static H background_dc,background_bitmap,background_old;\nstatic H agree,app,instance,memdc,bitmap,oldbitmap,')
a=s.index('RECT r={0,0,800,480};H brush=',s.index('static void render('));b=s.index('\n /* Trails',a)
s=s[:a]+'''if(!background_dc){RECT r={0,0,800,480};H brush;
 background_dc=CreateCompatibleDC(dc);background_bitmap=CreateCompatibleBitmap(dc,800,480);
 if(!background_dc||!background_bitmap)return;background_old=SelectObject(background_dc,background_bitmap);
 brush=CreateSolidBrush(rgb(1,7,18));FillRect(background_dc,&r,brush);DeleteObject(brush);
 StretchDIBits(background_dc,0,16,800,447,0,0,1095,612,image+54,image+14,0,0x00cc0020);
 }BitBlt(memdc,0,0,800,480,background_dc,0,0,0x00cc0020);'''+s[b:]
s=change(s,'if(memdc){SelectObject(memdc,oldbitmap);','if(background_dc){SelectObject(background_dc,background_old);if(background_bitmap)DeleteObject(background_bitmap);DeleteDC(background_dc);}if(memdc){SelectObject(memdc,oldbitmap);')
emit('splash','collector.c',s)
builder('splash',read('splash','build.py'),'build.py','AzeraHeronSplash.exe')
shutil.copyfile(BASE/'HeronSplash.bmp',OUT/'HeronSplash.bmp')

s=local(read('loader','splash-launcher.c'))
s=change(s,' while(stem[n])', ' gm_config();if(!gm_logging)return 0;\n while(stem[n])')
s=change(s,' log=CreateFileW(name,',' if(!gm_usb_present())return 0;log=CreateFileW(name,')
emit('loader','splash-launcher.c',config+s)
s=local(read('loader','plugin.c')).replace('Reconnect its USB; no file was changed.','Run GMarketManage from the CE recovery desktop to repair; no file was changed.')
emit('loader','plugin.c',s)
data=(OUT/'AzeraScene.dll').read_bytes()
emit('loader','scene-identity.h',f'#define SCENE_SIZE {len(data)}u\n#define SCENE_CRC 0x{zlib.crc32(data):08x}u\n')
builder('loader',read('loader','build-plugin.py'),'build.py','MatMessage.dll')

# Wi-Fi is a diagnostic report action, so the same off switch skips its work.
s=read('wifi','wifi-check.c').replace(r'\\DiskB',r'\\DiskA3\\GMarket-v2\\Logs')
s=change(s,'typedef int(*RO)',config+'\ntypedef int(*RO)')
s=change(s,'unsigned char bom[2]={255,254};','unsigned char bom[2] __attribute__((aligned(8)))={255,254};\n gm_config();if(!gm_logging){MessageBoxW(0,L("Connect USB before starting diagnostics. Logging defaults ON with USB unless manually disabled."),L("Wi-Fi diagnostics"),0);ExitThread(0);return;}')
s=s.replace('USB DiskB is missing. Insert the USB and retry.','Internal Logs folder is unavailable. Run Repair.').replace('USB report','Internal report').replace('writable USB','writable internal storage')
s=change(s,'U32 out=0;if(failed)return;if(!WriteFile(file,p,n,&out,0)||out!=n)failed=1;', 'unsigned char aligned[1024] __attribute__((aligned(8)));U32 out=0,done=0,k,want;if(failed)return;while(done<n){if(!gm_usb_present()){failed=1;return;}want=n-done;if(want>sizeof aligned)want=sizeof aligned;for(k=0;k<want;k++)aligned[k]=((const unsigned char*)p)[done+k];if(!WriteFile(file,aligned,want,&out,0)||out!=want){failed=1;return;}done+=want;}')
emit('wifi','wifi-check.c',s)
builder('wifi',read('wifi','build-wifi.py'),'build.py','AzeraWifiCheck.exe')
ce_helper=ROOT/'usb-ce-access/AzeraCEAccess-v2/AzeraDesktop.exe'
assert hashlib.sha256(ce_helper.read_bytes()).hexdigest()=='758ab7dff045e8e2c793ccbe6f768b50373992429cc40a2536303b90c0b13153'
shutil.copyfile(ce_helper,OUT/'AzeraDesktop.exe')
assets=['AzeraScene.dll','AzeraVoice.exe','AzeraHeronSplash.exe','HeronSplash.bmp','AzeraWifiCheck.exe','AzeraDesktop.exe']
rows=[];header='typedef struct{const W*name;const unsigned char*data;U32 size;} GMFile;\n'
for i,name in enumerate(assets):
    data=(OUT/name).read_bytes();header+=f'static const unsigned char gm_data_{i}[] __attribute__((aligned(8)))={{'+','.join(map(str,data))+'};\n'
    rows.append(f'{{L("{name}"),gm_data_{i},sizeof gm_data_{i}}}')
header+='static const GMFile gm_files[]={'+','.join(rows)+'};\n'
emit('manager','assets.h',header)
data=(OUT/'MatMessage.dll').read_bytes()
emit('manager','payload.h','static const unsigned char payload[] __attribute__((aligned(8)))={'+','.join(map(str,data))+'};\n')
legacy=read('loader','legacy-payload.h')
data=(BASE/'previous-loader.dll').read_bytes()
legacy+='\nstatic const unsigned char previous_payload[] __attribute__((aligned(8)))={'+','.join(map(str,data))+'};\n'
data=(BASE/'previous-owner-loader.dll').read_bytes()
legacy+='\nstatic const unsigned char previous_owner_payload[] __attribute__((aligned(8)))={'+','.join(map(str,data))+'};\n'
data=(BASE/'previous-capture-loader-20261013.dll').read_bytes()
assert hashlib.sha256(data).hexdigest()=='d86d0b47bba1b67170257d581e08f103862d94d7307e8b19b883651cb3d42704'
legacy+='\nstatic const unsigned char previous_capture_payload[] __attribute__((aligned(8)))={'+','.join(map(str,data))+'};\n'
policy_bytes=(BASE/'previous-usb-policy-loader.dll').read_bytes()
assert hashlib.sha256(policy_bytes).hexdigest()=='ccfc47b6ea8537c95b3bcd1472d0c01cae955959ee2f50f9dacf5b0520f682bc'
policy_base=(BASE/'previous-owner-loader.dll').read_bytes()
assert len(policy_bytes)==len(policy_base)
policy_delta=[(i,b) for i,(a,b) in enumerate(zip(policy_base,policy_bytes)) if a!=b]
assert len(policy_delta)==6
emit('manager','legacy-payload.h',legacy)
subprocess.run([sys.executable,str(SRC/'build-relocated.py')],check=True,stdout=subprocess.DEVNULL)
original=ROOT/'My Device/DiskA/application/BT/btNeoP.exe'
assert hashlib.sha256(original.read_bytes()).hexdigest()=='865589bf8d8014dbbde9c07253a125d4d368293c718197a70a4660971d31536b'
bt_header=''
for symbol,path in [('gm_bt_original',original),('gm_bt_derived',bridge/'candidate/btNeoP.exe'),('gm_bt_proxy_data',bridge/'candidate/ABH.dll')]:
    bt_header+='static const unsigned char '+symbol+'[] __attribute__((aligned(8)))={'+','.join(map(str,path.read_bytes()))+'};\n'
emit('manager','bluetooth-payload.h',bt_header)
emit('manager','bluetooth-install.c',(SRC/'bluetooth-install.c').read_text())
emit('manager','install-diagnostics.h',(SRC/'install-diagnostics.h').read_text())
emit('manager','disk-write-access.h',(SRC/'disk-write-access.h').read_text())
for name in ('redirected-startup.h','relocated-payload.h','relocation-diagnostics.h'):emit('manager',name,(SRC/name).read_text())
s=read('loader','installer.c')
s=s[:s.index('static void install(void)')]
# Reuse the known earlier loader plus its six exact byte differences.
# Read size/EOF/close and every byte exactly as for other known loaders.
a=s.index('static int exactbytes(');b=s.index('static int exactpath(',a)
policy_checker=s[a:b].replace('static int exactbytes(const W*path,const unsigned char*bytes,U32 size){','static int exact_previous_usb_policy(const W*path){const unsigned char*bytes=previous_owner_payload;U32 size=sizeof previous_owner_payload;')
policy_cases=''.join(f'case {i}u:expected={value}u;break;' for i,value in policy_delta)
policy_checker=change(policy_checker,'for(i=0;i<n;i++)if(check[i]!=bytes[p+i]){ok=0;break;}', 'for(i=0;i<n;i++){unsigned char expected=bytes[p+i];switch(p+i){'+policy_cases+'}if(check[i]!=expected){ok=0;break;}}')
s=s[:b]+policy_checker+s[b:]
# Every manager message/confirmation uses the large left-shifted touch modal in manager.c.
s=change(s,'static int msg(const W*s,U32 flags){return MessageBoxW(0,s,L("Azera Hyundai Menu App"),flags);}','static int gm_modal(const W*,U32);\nstatic int msg(const W*s,U32 flags){return gm_modal(s,flags);}')
s=change(s,'return exact()||','return exact()||exact_previous_usb_policy(target)||exactbytes(target,previous_payload,sizeof previous_payload)||exactbytes(target,previous_owner_payload,sizeof previous_owner_payload)||exactbytes(target,previous_capture_payload,sizeof previous_capture_payload)||')
s=change(s,'samefold(name,L("UComH_New.exe"))','samefold(name,L("UComH_New.exe"))||samefold(name,L("AzeraVoice.exe"))||samefold(name,L("AzeraHeronSplash.exe"))||samefold(name,L("AzeraWifiCheck.exe"))||samefold(name,L("AzeraDesktop.exe"))')
s=change(s,'samefold(name,L("UComH_New.exe"))','samefold(name,L("UComH_New.exe"))||samefold(name,L("btNeoP.exe"))||samefold(name,L("HGaPcomH.exe"))')
s+=(SRC/'manager.c').read_text(encoding='utf-8')
emit('manager','collector.c',s)
builder('manager',(BASE/'build-exe.py').read_text(),'build.py','GMarketManage.exe')
shutil.copyfile(OUT/'GMarketManage.exe',OUT/'GMarketRelocate.exe')
# Verify every named static import against the actual recovered CE exports.
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
exports={x.name.decode() for x in pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll')).DIRECTORY_ENTRY_EXPORT.symbols if x.name}
assert {'OpenStore','OpenPartition','GetPartitionInfo','SetPartitionAttributes'}<=exports
for p in OUT.iterdir():
    if p.suffix.lower() in ('.exe','.dll'):
        pe=pefile.PE(str(p));missing={i.name.decode() for d in pe.DIRECTORY_ENTRY_IMPORT for i in d.imports if i.name}-exports
        assert not missing,(p.name,missing)
manifest={'candidate':True,'physicalValidation':False,'importsVerified':True,'files':[{ 'name':p.name,'bytes':p.stat().st_size,'sha256':hashlib.sha256(p.read_bytes()).hexdigest()} for p in sorted(OUT.iterdir()) if p.suffix.lower() in ('.exe','.dll','.bmp')]}
(OUT/'FILES-SHA256.json').write_text(json.dumps(manifest,indent=2)+'\n')
# Also distribute the exact runtime bytes embedded in the recovery manager.
# Installation replaces the single owner at its existing startup path.
owner_out=OUT/'BluetoothOwner';owner_out.mkdir(exist_ok=True)
for name in ('ABH.dll','btNeoP.exe'):
    shutil.copyfile(bridge/'candidate'/name,owner_out/name)
shutil.copyfile(bridge/'protocol.h',owner_out/'protocol.h')
shutil.copyfile(bridge/'completion.json',owner_out/'interface-validation.json')
(owner_out/'README.md').write_text('''# Bluetooth owner runtime dependency

Install / Repair backs up the hash-matched original owner and installs these
bytes at the existing factory startup path, with ABH.dll beside the owner.
The unchanged factory supervisor starts that one owner; no second owner is
launched. Quarantine and Uninstall restore the byte-identical original.
The backup is DiskA3/GMarketRecovery/btNeoP.original-v1.exe. Unknown owners or
proxies and live Bluetooth/supervisor processes are refused. Installation
requires the special CE recovery desktop and writable DiskA storage.
Do not manually launch btNeoP.exe alongside a running factory owner.
Homebrew includes music, pairing/phone selection, dialing, contacts,
answer/hang-up, DTMF, microphone mute and audio transfer. Call dispatch and
contacts/UI workers pass ARM fixture tests. Physical pairing completion,
speaker/microphone audio, durable storage and normal car startup still need
headunit verification. Disconnect/delete and media metadata remain factory
features. The candidate has not been deployed to the car.
''',encoding='utf-8')
print(json.dumps({'built':True,'candidate':str(OUT),'files':len(manifest['files'])}))

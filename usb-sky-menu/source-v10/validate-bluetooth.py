"""Host-only unit checks: genuine OEM music status gates transport.

Compiles the isolated controller with mocked OEM exports; no ARM binary/device
is executed and no Bluetooth/serial requests are submitted.
"""
from pathlib import Path
import json
import subprocess
import tempfile

SRC = Path(__file__).resolve().parent
ROOT = SRC.parents[1]
zig = ROOT / 'analysis/collector-tools/ziglang/zig.exe'
harness = r'''
typedef unsigned int U32;
typedef unsigned short W;
typedef void *H;
#define L(s) ((const W*)L##s)
static int calls, handles, raw=-1, music=-1, musiccalls, finds, sends;
static int authority=0x13,basic=1;
static int rawgetter(void){calls++;return raw;}
static int musicgetter(void){musiccalls++;return music;}
static int authoritygetter(void){return authority;}
static int basicgetter(void){return basic;}
static H GetModuleHandleW(const W *name){handles++;return (H)1;}
static H findwindow(const W *name,const W *title){finds++;return (H)2;}
static int sendmessage(H h,U32 m,U32 w,U32 l){sends++;return 0;}
static void *oemexport(H module,const W *name){
 if(name[0]=='l'){
  if(name[2]=='o')return name[9]=='B'?(void*)basicgetter:(void*)authoritygetter;
  return name[1]=='T'?(void*)musicgetter:(void*)rawgetter;
 }
 if(name[0]=='F')return (void*)findwindow;
 if(name[0]=='S')return (void*)sendmessage;
 return 0;
}
#include "BLUETOOTH_SOURCE"
int main(void){
 const W *connection,*song;
 bluetooth_init(); connection=bluetooth_connection_text();song=bluetooth_song_text();
 raw=0;bluetooth_poll();
#ifdef AZERA_STANDALONE
 if(handles||calls||musiccalls||bt_module_status!=-1||bt_music_status!=-1)return 1;
#else
 if(handles!=4||calls!=1||musiccalls!=1||bt_module_status!=0)return 2;
 raw=1;bluetooth_poll();if(bt_module_status!=1||bluetooth_connected())return 3;
 raw=255;bluetooth_poll();if(bt_module_status!=255||bluetooth_connected())return 4;
#endif
 if(song!=bluetooth_song_text()||bluetooth_connected())return 5;
 bluetooth_previous();bluetooth_next();
 if(bt_request_status!=bluetooth_request_text()||sends||finds||bluetooth_connected())return 6;
#ifndef AZERA_STANDALONE
 music=1;raw=0;bluetooth_poll();if(!bluetooth_connected())return 7;
 if(bluetooth_source_active())return 15;
 bluetooth_select_source();if(sends)return 16;
 authority=0x20;bluetooth_poll();if(!bluetooth_source_active())return 17;
 basic=0;bluetooth_poll();if(bluetooth_source_active())return 18;
 basic=1;bluetooth_poll();bluetooth_select_source();if(sends)return 19;
 bluetooth_previous();bluetooth_next();if(sends!=2||finds!=2)return 8;
 music=2;bluetooth_poll();if(bluetooth_connected())return 9;
 bluetooth_previous();if(sends!=2)return 10;
 music=255;bluetooth_poll();if(bluetooth_connected())return 11;
 music=0;bluetooth_poll();if(bluetooth_connected())return 12;
 bt_music_getter=0;bluetooth_poll();if(bluetooth_connected())return 13;
 bluetooth_next();if(sends!=2)return 14;
#endif
 return 0;
}
'''.replace('BLUETOOTH_SOURCE', (SRC / 'bluetooth.c').as_posix())
results=[]
with tempfile.TemporaryDirectory(prefix='azera-bt-mock-') as temporary:
    path=Path(temporary)
    (path/'harness.c').write_text(harness,encoding='utf-8')
    for standalone in [False,True]:
        exe=path/('standalone.exe' if standalone else 'plugin.exe')
        command=[str(zig),'cc','-fshort-wchar',str(path/'harness.c'),'-o',str(exe)]
        if standalone:command.insert(2,'-DAZERA_STANDALONE')
        subprocess.run(command,check=True,capture_output=True,text=True)
        subprocess.run([str(exe)],check=True,capture_output=True,text=True)
        results.append({'mode':'standalone' if standalone else 'OEM plugin','passed':True})
report={'tests':results,'scope':'Host mocks only; does not validate real Bluetooth connection, music or metadata.'}
(SRC.parent/'v10-bluetooth-validation.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
print(json.dumps(report,indent=2))

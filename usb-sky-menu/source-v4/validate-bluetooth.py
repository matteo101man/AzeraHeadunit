"""Host-only unit checks: a module flag never claims a phone connection.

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
static int calls, handles, raw=-1;
static int rawgetter(void){calls++;return raw;}
static H GetModuleHandleW(const W *name){handles++;return (H)1;}
static void *oemexport(H module,const W *name){return name[0]=='l'?(void*)rawgetter:0;}
#include "BLUETOOTH_SOURCE"
int main(void){
 const W *connection,*song;
 bluetooth_init(); connection=bluetooth_connection_text();song=bluetooth_song_text();
 raw=0;bluetooth_poll();
#ifdef AZERA_STANDALONE
 if(handles||calls||bt_module_status!=-1)return 1;
#else
 if(handles!=2||calls!=1||bt_module_status!=0)return 2;
 raw=1;bluetooth_poll();if(bt_module_status!=1)return 3;
 raw=255;bluetooth_poll();if(bt_module_status!=255)return 4;
#endif
 if(connection!=bluetooth_connection_text()||song!=bluetooth_song_text())return 5;
 bluetooth_previous();bluetooth_next();
 if(bt_request_status!=bluetooth_request_text())return 6;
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
(SRC.parent/'v4-bluetooth-validation.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
print(json.dumps(report,indent=2))

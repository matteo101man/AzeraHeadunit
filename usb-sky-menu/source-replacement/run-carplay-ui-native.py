"""Original-ROM CarPlay page and actual policy publisher IPC; no USB phone here."""
from pathlib import Path
import re
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
def expand(p):return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1]),p.read_text(),flags=re.M)
policy=expand(ROOT/'carplay-ce/app-control.c')+'\n'+expand(ROOT/'carplay-ce/ce-app-control.c')
source=(HERE/'run-native.py').read_text();marker='static U32 step,detail[12],checks;';assert source.count(marker)==1
helpers=r'''
extern H CreateThread(void*,U32,U32(*)(void*),void*,U32,U32*);
extern int GetExitCodeThread(H,U32*);
static CP_APP_CONTROL cp_policy;static CP_CE_APP_CONTROL cp_publisher;
static volatile U32 cp_stop,cp_ready,cp_commands,cp_closed;static H cp_thread;
static U32 cp_ui_results[32]={0x55435a41,1};
static U32 cp_publish_worker(void*unused){U32 r,last=0;(void)unused;
 if(cp_app_begin(&cp_policy,71,GetTickCount()))return 1;
 cp_app_update(&cp_policy,CP_APP_WAITING,0,1,0,0,1);
 if(cp_ce_app_open(&cp_publisher,&cp_policy,GetTickCount()))return 2;cp_ready=1;
 while(!cp_stop){r=cp_ce_app_poll(&cp_publisher,&cp_policy,GetTickCount());if(r!=CP_APP_OK&&r!=CP_APP_BUSY)return 3;if(cp_policy.last_sequence!=last){last=cp_policy.last_sequence;cp_commands++;}Sleep(20);}
 while(cp_ce_app_close(&cp_publisher)){Sleep(20);}cp_app_stop(&cp_policy);cp_closed=1;return 0;
}
static int cp_ui_wait(H controller,U32 field,U32 expected,U32 timeout){U32 start=GetTickCount();while(GetTickCount()-start<timeout){if((U32)SendMessageW(controller,0x8401,field,0)==expected)return 1;Sleep(25);}return 0;}
static int cp_ui_nonzero(H controller,U32 field,U32 timeout){U32 start=GetTickCount();while(GetTickCount()-start<timeout){U32 value=SendMessageW(controller,0x8401,field,0);if(value&&value!=0xffffffffu)return 1;Sleep(25);}return 0;}
static int cp_end(void){U32 code=259;if(!cp_thread)return 1;cp_stop=1;if(WaitForSingleObject(cp_thread,5000)!=0||!GetExitCodeThread(cp_thread,&code)||code||!CloseHandle(cp_thread))return 0;cp_thread=0;return cp_closed==1;}
static void cp_ui_save(void){H f;U32 n=0;f=CreateFileW(L("\DiskB\carplay-ui-info.bin"),0x40000000u,0,0,2,0x80,0);if(f!=(H)0xffffffffu){WriteFile(f,cp_ui_results,sizeof cp_ui_results,&n,0);FlushFileBuffers(f);CloseHandle(f);}}
'''
# Literal Windows paths in the embedded C need two C backslashes.
helpers=helpers.replace('L("\\DiskB\\carplay-ui-info.bin")','L("\\\\DiskB\\\\carplay-ui-info.bin")')
source=source.replace(marker,policy+'\n'+helpers+'\n'+marker)
anchor=' session=SendMessageW(controller,0x8401,1,0);if(!session){finish(0);return;}q[3]=session;';assert source.count(anchor)==1
probe=r'''
 step=50;pen_tap(app,(448u<<16)|400u);Sleep(250);pen_tap(app,(273u<<16)|585u);
 if(!cp_ui_wait(controller,17,20,2000)||!cp_ui_wait(controller,240,0,2000)||SendMessageW(controller,0x8401,241,0)!=0){finish(0);return;}cp_ui_results[2]=1;
 OutputDebugStringW(L("GM CARPLAY PAGE UNAVAILABLE"));Sleep(1500);
 pen_tap(app,(330u<<16)|210u);Sleep(200);if(SendMessageW(controller,0x8401,240,0)!=0||cp_commands){finish(0);return;}cp_ui_results[3]=1;
 cp_thread=CreateThread(0,0,cp_publish_worker,0,0,0);if(!cp_thread){finish(0);return;}
 if(!cp_ui_wait(controller,241,1,4000)){finish(0);return;}cp_ui_results[4]=1;
 step=51;pen_tap(app,(330u<<16)|210u);if(!cp_ui_nonzero(controller,244,4000)){finish(0);return;}cp_ui_results[5]=1;
 OutputDebugStringW(L("GM CARPLAY PAIRING WINDOW OPEN"));Sleep(1700);
 step=52;pen_tap(app,(330u<<16)|585u);if(!cp_ui_wait(controller,244,0,4000)){finish(0);return;}cp_ui_results[6]=1;
 if(cp_commands!=2){detail[0]=cp_commands;finish(0);return;}cp_ui_results[7]=1;
 step=53;if(!cp_end()){finish(0);return;}cp_ui_results[8]=1;
 if(!cp_ui_wait(controller,241,0,4000)){finish(0);return;}cp_ui_results[9]=1;
 pen_tap(app,(448u<<16)|96u);Sleep(200);OutputDebugStringW(L("GM NATIVE CARPLAY UI POLICY PASS"));
'''
source=source.replace(anchor,probe+anchor).replace('static void finish(int pass){W text[210];','static void finish(int pass){W text[210];cp_ui_results[10]=cp_end();cp_ui_save();')
source=source.replace('seconds=85,','seconds=120,')
needle="OUT.mkdir(exist_ok=True);shutil.copyfile(console,OUT/'native-console.txt')";assert source.count(needle)==1
source=source.replace(needle,"raw=(SHARE/'carplay-ui-info.bin').read_bytes();import struct\nvalues=list(struct.unpack('<32I',raw));passed=passed and values[:2]==[0x55435a41,1] and values[2:11]==[1]*9 and not any(values[11:]);report['passed']=passed;report['nativeCarPlayUIPolicyTested']=passed;report['CarPlayPolicyFixtureOnly']=True;report['nativeUSBReceiverIntegrated']=False;report['CarPlayUIResults']=values;report['baseRunnerSHA256']=hashlib.sha256((HERE/'run-native.py').read_bytes()).hexdigest();report['policySourceSHA256']={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in [ROOT/'carplay-ce'/n for n in ['app-control.c','app-control.h','ce-app-control.c','ce-app-control.h']]}\n"+needle)
exec(compile(source,str(Path(__file__)), 'exec'))

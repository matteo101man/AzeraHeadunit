"""Actual CE installer redirect/restore and relocated supervisor/owner in RAM."""
from pathlib import Path
import sys,subprocess,shutil,json,hashlib,time,psutil,re
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];OUT=HERE.parent/'GMarket-v2-candidate'
assert not any((p.info['name'] or '').lower()=='cerf.exe' for p in psutil.process_iter(['name']))
fixture=ROOT/'analysis/prototypes/usb-startup/gmarket-relocated-test';share=fixture/'share';share.mkdir(parents=True,exist_ok=True)
previous_reports={p.name for p in share.glob('GMarket-install-*.txt')}
(share/'emulator-only.txt').write_text('Disposable original-ROM relocation test')
shutil.copyfile(OUT/'GMarketManage.exe',share/'GMarketRelocate.exe')
tested_manager_sha=hashlib.sha256((share/'GMarketRelocate.exe').read_bytes()).hexdigest()
shutil.copyfile(ROOT/'My Device/DiskA/application/systemCfg.xml',share/'FactoryConfig.xml')
shutil.copyfile(ROOT/'My Device/DiskA/application/UComH_New.exe',share/'FactoryController.exe')
shutil.copyfile(ROOT/'My Device/DiskA/application/BT/btNeoP.exe',share/'FactoryOwner.exe')
for name in ('osapi.dll','ewclass.dll','hmi.dll','gfile.dll','zlibce600.dll'):shutil.copyfile(ROOT/'My Device/DiskA/Shared'/name,share/name)
for src in (ROOT/'My Device/DiskA/application/BT').glob('*'):
 if src.suffix.lower() in ('.gcf','.dat'):shutil.copyfile(src,share/src.name)
bridge=ROOT/'analysis/prototypes/bt-owner-bridge'
(fixture/'protocol.h').write_bytes((bridge/'protocol.h').read_bytes())
code=r'''
__attribute__((used)) volatile AB_U32 relocated_native_marker=0x47524c31u;
extern int CreateDirectoryW(const AB_W*,void*);
extern int CopyFileW(const AB_W*,const AB_W*,int);
extern AB_U32 GetFileAttributesW(const AB_W*);
extern int CreateProcessW(const AB_W*,AB_W*,void*,void*,int,AB_U32,void*,const AB_W*,void*,void*);
extern AB_U32 GetWindowThreadProcessId(AB_H,AB_U32*);
extern int PostMessageW(AB_H,AB_U32,AB_U32,AB_U32);
extern AB_U32 WaitForSingleObject(AB_H,AB_U32);
extern int GetSystemMemoryDivision(AB_U32*,AB_U32*,AB_U32*);
extern AB_U32 SetSystemMemoryDivision(AB_U32);
extern int RegOpenKeyExW(AB_H,const AB_W*,AB_U32,AB_U32,AB_H*);
extern int RegQueryValueExW(AB_H,const AB_W*,AB_U32*,AB_U32*,void*,AB_U32*);
extern int RegCloseKey(AB_H);
extern AB_H CreateFileW(const AB_W*,AB_U32,AB_U32,void*,AB_U32,AB_U32,AB_H);
extern int WriteFile(AB_H,const void*,AB_U32,AB_U32*,void*);
extern int FlushFileBuffers(AB_H);
extern void ExitThread(AB_U32);
void __aeabi_memclr4(void*p,AB_U32 n){volatile unsigned char*s=p;while(n--)*s++=0;}
#define W(s) ((const AB_W*)L##s)
static int launch_is(const AB_W*expected){AB_H key;AB_W s[260];AB_U32 n=520,type=0,i=0;int e;
 if(RegOpenKeyExW((AB_H)0x80000002u,W("Init"),0,0x20019,&key))return 0;
 e=RegQueryValueExW(key,W("Launch100"),0,&type,s,&n);RegCloseKey(key);if(e||type!=1)return 0;
 while(s[i]&&s[i]==expected[i])i++;return s[i]==expected[i];}
static int maintenance(AB_U32 action){AB_U32 pi[4]={0},si[17]={68},start,pid=0;AB_H w=0,dialog;int confirmed=0;
 if(!CreateProcessW(W("\\DiskB\\GMarketRelocate.exe"),0,0,0,0,0,0,0,si,pi))return 0;
 start=GetTickCount();while(GetTickCount()-start<10000u){w=FindWindowW(W("GMarketRecovery"),0);if(w){GetWindowThreadProcessId(w,&pid);if(pid==pi[2])break;}Sleep(100);}
 if(!w||pid!=pi[2])return 0;PostMessageW(w,0x111,action,0);start=GetTickCount();
 while(GetTickCount()-start<10000u){dialog=FindWindowW(0,W("Azera Hyundai Menu App"));if(dialog){PostMessageW(dialog,0x111,6,0);confirmed=1;break;}Sleep(100);}
 if(!confirmed)return 0;Sleep(1000);start=GetTickCount();
 while(GetTickCount()-start<25000u){PostMessageW(w,0x10,0,0);if(WaitForSingleObject((AB_H)pi[0],200)==0){CloseHandle((AB_H)pi[0]);CloseHandle((AB_H)pi[1]);return 1;}}
 return 0;}
void CollectorEntry(void){AB_U32 store=0,ram=0,page=0,pi[4]={0},si[17]={68},i,n;int ok=1;AB_H done;
 if(GetFileAttributesW(W("\\DiskB\\emulator-only.txt"))==0xffffffffu||GetFileAttributesW(W("\\DiskA"))!=0xffffffffu||GetFileAttributesW(W("\\DiskA3"))!=0xffffffffu){ExitThread(1);return;}
 if(!GetSystemMemoryDivision(&store,&ram,&page)||page!=4096||ram<8192){ExitThread(2);return;}SetSystemMemoryDivision(store+4096);
 CreateDirectoryW(W("\\DiskA"),0);CreateDirectoryW(W("\\DiskA\\Application"),0);CreateDirectoryW(W("\\DiskA\\Application\\BT"),0);CreateDirectoryW(W("\\DiskA\\Shared"),0);CreateDirectoryW(W("\\DiskA3"),0);
 if(!CopyFileW(W("\\DiskB\\FactoryConfig.xml"),W("\\DiskA\\Application\\systemCfg.xml"),1)||!CopyFileW(W("\\DiskB\\FactoryController.exe"),W("\\DiskA\\Application\\UComH_New.exe"),1)||!CopyFileW(W("\\DiskB\\FactoryOwner.exe"),W("\\DiskA\\Application\\BT\\btNeoP.exe"),1)){ExitThread(3);return;}
 CopyFileW(W("\\DiskB\\hmi.dll"),W("\\DiskA\\Shared\\hmi.dll"),1);CopyFileW(W("\\DiskB\\osapi.dll"),W("\\DiskA\\Shared\\osapi.dll"),1);CopyFileW(W("\\DiskB\\ewclass.dll"),W("\\DiskA\\Shared\\ewclass.dll"),1);
 CopyFileW(W("\\DiskB\\gfile.dll"),W("\\DiskA\\Shared\\gfile.dll"),1);
 CopyFileW(W("\\DiskB\\zlibce600.dll"),W("\\DiskA\\Shared\\zlibce600.dll"),1);
 if(!maintenance(101)||!launch_is(W("\\DiskA3\\GMarketBT\\AutoStartUp.exe"))){OutputDebugStringW(W("REDIRECT TEST INSTALL FAILED"));ExitThread(4);return;}
 OutputDebugStringW(W("REDIRECT TEST REGISTRY ACTIVATED"));
 if(!maintenance(105)||GetFileAttributesW(W("\\DiskA3\\GMarket-v2\\Logging.enabled"))==0xffffffffu){OutputDebugStringW(W("REDIRECT TEST LOGGING ON FAILED"));ExitThread(10);return;}
 OutputDebugStringW(W("REDIRECT TEST LOGGING ON PASS"));
 if(!maintenance(102)||!launch_is(W("AutoStartUp.exe"))){OutputDebugStringW(W("REDIRECT TEST RESTORE FAILED"));ExitThread(5);return;}
 OutputDebugStringW(W("REDIRECT TEST REGISTRY RESTORED"));
 if(!maintenance(101)||!launch_is(W("\\DiskA3\\GMarketBT\\AutoStartUp.exe"))){ExitThread(6);return;}
 AbStubStart();
 if(!CreateProcessW(W("\\DiskA3\\GMarketBT\\HGaPcomH.exe"),0,0,0,0,0,0,0,si,pi)){OutputDebugStringW(W("REDIRECT TEST SUPERVISOR FAILED"));ExitThread(7);return;}
 CloseHandle((AB_H)pi[0]);CloseHandle((AB_H)pi[1]);
 for(i=0;i<30;i++){Sleep(500);if(AbClient(AB_PING,0)==(AB_VALUE|AB_VERSION))break;}
 ok=i<30&&AbOwnerCount()==1;
 if(!ok){OutputDebugStringW(W("REDIRECT TEST IPC OR OWNER COUNT FAILED"));ExitThread(8);return;}
 done=CreateFileW(W("\\DiskA3\\GMarket-v2\\Logs\\relocated-native-fixture.txt"),0x40000000u,0,0,2,0x80,0);if(done!=(AB_H)-1){const AB_W marker[]=L"PASS";WriteFile(done,marker,8,&n,0);FlushFileBuffers(done);CloseHandle(done);}
 if(!maintenance(104)||!launch_is(W("\\DiskA3\\GMarketBT\\AutoStartUp.exe"))||AbOwnerCount()!=1){OutputDebugStringW(W("REDIRECT TEST LIVE COLLECT FAILED"));ExitThread(9);return;}
 OutputDebugStringW(W("REDIRECT TEST LIVE COLLECT PASS"));
 OutputDebugStringW(W("REDIRECT TEST PASS: NATIVE REGISTRY INSTALL RESTORE AND SINGLE RELOCATED OWNER IPC"));
 done=CreateFileW(W("\\DiskB\\relocated-native.done"),0x40000000u,0,0,2,0x80,0);if(done!=(AB_H)-1){const AB_W marker[]=L"PASS";WriteFile(done,marker,8,&n,0);FlushFileBuffers(done);CloseHandle(done);}ExitThread(0);
}
'''
(fixture/'collector.c').write_text('#include "protocol.h"\n'+(bridge/'client.c').read_text()+'\n'+(bridge/'supervisor-stub.c').read_text()+'\n'+code)
builder=(HERE/'base/build-exe.py').read_text();builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M)
builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r});OUT.mkdir(exist_ok=True)',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'").replace('assert not pe.get_warnings(),pe.get_warnings()',"assert all(w == 'Imported symbols contain entries typical of packed executables.' for w in pe.get_warnings()),pe.get_warnings()")
(fixture/'build.py').write_text(builder);subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
done=share/'relocated-native.done'
if done.exists():done.rename(share/('relocated-native.previous-'+str(time.time_ns())))
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));from test_azera_boot import run
result=run(tag='gmarket-relocated',guest_additions=True,application=False,seconds=120,usb_startup_test_root=share,usb_startup_positive_control=True,stop_on_private_exception=True,private_completion_marker=(r'\DiskB\relocated-native.done','PASS'))
console=ROOT/'analysis/emulator-tools/azera-gmarket-relocated-console.txt';text=console.read_text(errors='replace')
checks={name:marker in text for name,marker in {'registryActivated':'REDIRECT TEST REGISTRY ACTIVATED','registryRestored':'REDIRECT TEST REGISTRY RESTORED','singleRelocatedOwnerIPC':'REDIRECT TEST PASS: NATIVE REGISTRY INSTALL RESTORE AND SINGLE RELOCATED OWNER IPC'}.items()}
fresh=[p for p in share.glob('GMarket-install-*.txt') if p.name not in previous_reports]
checks['runtimeLoggingEnabled']='REDIRECT TEST LOGGING ON PASS' in text
checks['liveCollector']='REDIRECT TEST LIVE COLLECT PASS' in text
checks['startupRegistryCaptured']=any('REGISTRY VALUE | Depend100' in p.read_text(encoding='utf-16') and 'REGISTRY VALUE | Launch100' in p.read_text(encoding='utf-16') for p in fresh)
checks['runtimeLogCollected']=any('COLLECTED source | '+chr(92)+'DiskA3'+chr(92)+'GMarket-v2'+chr(92)+'Logs'+chr(92)+'relocated-native-fixture.txt' in p.read_text(encoding='utf-16') for p in fresh)
checks['verifiedInstaller']=any('Redirected startup ACTIVE' in p.read_text(encoding='utf-16') for p in fresh)
folder=OUT/'native-runs'/str(time.time_ns());folder.mkdir(parents=True);shutil.copyfile(console,folder/'relocated-console.txt')
report={'passed':all(checks.values()),'checks':checks,'managerSHA256':hashlib.sha256((OUT/'GMarketManage.exe').read_bytes()).hexdigest(),'physicalBootTested':False,'scope':'original CE ROM; disposable RAM DiskA/DiskA3, actual manager startup registry install/restore, relocated supervisor and owner, synthetic UComH window only; no physical audio or full hardware controller startup claim','log':str((folder/'relocated-console.txt').relative_to(ROOT)),'boot':result}
assert tested_manager_sha==hashlib.sha256((OUT/'GMarketManage.exe').read_bytes()).hexdigest(), 'Candidate changed during relocated native test'
(OUT/'relocated-native-validation.json').write_text(json.dumps(report,indent=2)+'\n');assert report['passed'],checks
print('Native redirected registry install/restore and single relocated owner IPC passed')

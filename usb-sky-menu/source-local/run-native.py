"""Disposable original-ROM test. No car/USB writes and no OEM files modified."""
from pathlib import Path
import sys,subprocess,json,shutil,zlib,psutil,hashlib,time
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];OUT=HERE.parent/'GMarket-v2-candidate'
assert not any((p.info['name'] or '').lower()=='cerf.exe' for p in psutil.process_iter(['name'])),'Existing emulator is running'
fixture=ROOT/'analysis/prototypes/usb-startup/gmarket-local-test';fixture.mkdir(exist_ok=True)
share=fixture/'share';share.mkdir(exist_ok=True)
(share/'emulator-only.txt').write_text('Disposable original-ROM test only')
previous_diagnostics={str(p) for p in share.rglob('GMarket-install-*.txt')}
shutil.copyfile(OUT/'GMarketManage.exe',share/'GMarketManage.exe')
shutil.copyfile(ROOT/'My Device/DiskA/application/BT/btNeoP.exe',share/'OriginalBt.exe')
(share/'BluetoothOwner').mkdir(exist_ok=True)
shutil.copyfile(OUT/'BluetoothOwner/btNeoP.exe',share/'BluetoothOwner/btNeoP.exe')
(share/'ManualCopy').mkdir(exist_ok=True)
shutil.copyfile(OUT/'GMarketManage.exe',share/'ManualCopy/GMarketCopyCheck.exe')
code=r'''
typedef unsigned int U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)L##s)
extern int CreateDirectoryW(const W*,void*);
extern int CopyFileW(const W*,const W*,int);
extern U32 GetFileAttributesW(const W*);
extern int CreateProcessW(const W*,W*,void*,void*,int,U32,void*,const W*,void*,void*);
extern U32 GetTickCount(void);
extern void Sleep(U32);
extern void OutputDebugStringW(const W*);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int ReadFile(H,void*,U32,U32*,void*);
extern int CloseHandle(H);
extern void ExitThread(U32);
extern H FindWindowW(const W*,const W*);
extern int PostMessageW(H,U32,U32,U32);
extern int GetSystemMemoryDivision(U32*,U32*,U32*);
extern U32 SetSystemMemoryDivision(U32);
extern H LoadLibraryW(const W*);
extern void*GetProcAddressW(H,const W*);
extern U32 WaitForSingleObject(H,U32);
extern U32 GetWindowThreadProcessId(H,U32*);
static unsigned char buffer[4096] __attribute__((aligned(8)));
static int verify(const W*path,U32 size,U32 expected){H h;U32 total=0,crc=0xffffffffu,n,i,j;int ok=1;
 h=CreateFileW(path,0x80000000u,1,0,3,0,0);if(h==(H)-1)return 0;
 while(1){if(!ReadFile(h,buffer,sizeof buffer,&n,0)){ok=0;break;}if(!n)break;total+=n;if(total>size){ok=0;break;}for(i=0;i<n;i++){crc^=buffer[i];for(j=0;j<8;j++)crc=(crc>>1)^((0u-(crc&1))&0xedb88320u);}}
 if(!CloseHandle(h))ok=0;return ok&&total==size&&~crc==expected;
}
static int manual_check(void){
 U32 pi[4]={0},si[17]={68},start,pid=0;H w=0,dialog;int confirmed=0;
 if(!CreateProcessW(L("\\DiskB\\ManualCopy\\GMarketCopyCheck.exe"),0,0,0,0,0,0,0,si,pi))return 0;
 start=GetTickCount();while(GetTickCount()-start<8000u){w=FindWindowW(L("GMarketRecovery"),0);if(w){GetWindowThreadProcessId(w,&pid);if(pid==pi[2])break;}Sleep(100);}
 if(!w||pid!=pi[2])return 0;PostMessageW(w,0x111,101,0);start=GetTickCount();
 while(GetTickCount()-start<8000u){dialog=FindWindowW(0,L("Azera Hyundai Menu App"));if(dialog){PostMessageW(dialog,0x111,6,0);confirmed=1;break;}Sleep(100);}
 if(!confirmed)return 0;Sleep(2000);start=GetTickCount();
 while(GetTickCount()-start<10000u){PostMessageW(w,0x10,0,0);if(WaitForSingleObject((H)pi[0],200)==0){CloseHandle((H)pi[1]);CloseHandle((H)pi[0]);OutputDebugStringW(L("GM TEST MANUAL COPY CHECKER CLOSED"));return 1;}}
 return 0;
}
void CollectorEntry(void){U32 pi[4]={0},si[17]={68},start;H w=0,dialog;int sent=0,confirmed=0,ok=1;
 if(GetFileAttributesW(L("\\DiskB\\emulator-only.txt"))==0xffffffffu||GetFileAttributesW(L("\\DiskA3"))!=0xffffffffu){OutputDebugStringW(L("GM TEST REFUSED: volume guard"));ExitThread(1);return;}
 /* Disposable emulator object store, not the car's DiskA3 flash volume. */
 {U32 store=0,ram=0,page=0;if(!GetSystemMemoryDivision(&store,&ram,&page)||page!=4096||ram<7168){OutputDebugStringW(L("GM TEST RAM STORE UNAVAILABLE"));ExitThread(2);return;}SetSystemMemoryDivision(store+3072);}
 if(!CreateDirectoryW(L("\\DiskA3"),0)){ExitThread(2);return;}
 if(GetFileAttributesW(L("\\DiskA"))!=0xffffffffu){OutputDebugStringW(L("GM TEST REFUSED: existing DiskA volume"));ExitThread(2);return;}
 if(!CreateDirectoryW(L("\\DiskA"),0)||!CreateDirectoryW(L("\\DiskA\\application"),0)||!CreateDirectoryW(L("\\DiskA\\application\\BT"),0)||!CopyFileW(L("\\DiskB\\OriginalBt.exe"),L("\\DiskA\\application\\BT\\btNeoP.exe"),1)){ExitThread(2);return;}
 if(!CreateProcessW(L("\\DiskB\\GMarketManage.exe"),0,0,0,0,0,0,0,si,pi)){OutputDebugStringW(L("GM TEST MANAGER LAUNCH FAILED"));ExitThread(3);return;}
 if(pi[1])CloseHandle((H)pi[1]);OutputDebugStringW(L("GM TEST MANAGER LAUNCHED"));start=GetTickCount();
 while(GetTickCount()-start<90000u){
  if(!sent){w=FindWindowW(L("GMarketRecovery"),0);if(w){PostMessageW(w,0x111,101,0);sent=1;OutputDebugStringW(L("GM TEST REPAIR BUTTON"));}}
  if(sent&&!confirmed){dialog=FindWindowW(0,L("Azera Hyundai Menu App"));if(dialog){PostMessageW(dialog,0x111,6,0);confirmed=1;OutputDebugStringW(L("GM TEST CONFIRMED"));}}
  if(GetFileAttributesW(L("\\DiskA3\\Isv\\MatMessage.dll"))!=0xffffffffu)break;Sleep(100);
 }
 CHECKS
 if(ok){H scene=LoadLibraryW(L("\\DiskA3\\GMarket-v2\\AzeraScene.dll"));if(!scene||!GetProcAddressW(scene,L("MatM_WndProc"))){ok=0;OutputDebugStringW(L("GM TEST INTERNAL SCENE LOAD FAILED"));}else OutputDebugStringW(L("GM TEST INTERNAL SCENE LOAD PASS"));}
 if(ok){U32 local[4]={0},pid=0;PostMessageW(w,0x10,0,0);if(WaitForSingleObject((H)pi[0],5000)!=0){ok=0;OutputDebugStringW(L("GM TEST EXTERNAL MANAGER DID NOT CLOSE"));}
  else if(!manual_check()){ok=0;OutputDebugStringW(L("GM TEST MANUAL COPY CHECKER FAILED"));}
  else if(!CreateProcessW(L("\\DiskA3\\GMarketRecovery\\GMarketManage.exe"),0,0,0,0,0,0,0,si,local)){ok=0;OutputDebugStringW(L("GM TEST INTERNAL RECOVERY LAUNCH FAILED"));}
  else{Sleep(1500);w=FindWindowW(L("GMarketRecovery"),0);if(w)GetWindowThreadProcessId(w,&pid);if(pid!=local[2]){ok=0;OutputDebugStringW(L("GM TEST INTERNAL RECOVERY WINDOW FAILED"));}else OutputDebugStringW(L("GM TEST INTERNAL RECOVERY LAUNCH PASS"));CloseHandle((H)local[1]);CloseHandle((H)local[0]);}}
 if(ok){U32 restore_start=GetTickCount();int restore_confirmed=0;PostMessageW(w,0x111,102,0);
  while(GetTickCount()-restore_start<20000u){
   dialog=FindWindowW(0,L("Azera Hyundai Menu App"));if(dialog&&!restore_confirmed){PostMessageW(dialog,0x111,6,0);restore_confirmed=1;}
   if(GetFileAttributesW(L("\\DiskA3\\Isv\\MatMessage.dll"))==0xffffffffu)break;Sleep(100);
  }
  if(GetFileAttributesW(L("\\DiskA3\\Isv\\MatMessage.dll"))!=0xffffffffu||!verify(L("\\DiskA\\application\\BT\\btNeoP.exe"),ORIGINAL_SIZE,ORIGINAL_CRC))ok=0;
  if(ok)OutputDebugStringW(L("GM TEST ORIGINAL BLUETOOTH RESTORE PASS"));
 }
 if(ok)OutputDebugStringW(L("GM TEST PASS: RECOVERY AND ALL INTERNAL PAYLOADS VERIFIED"));else OutputDebugStringW(L("GM TEST FAIL: INTERNAL PAYLOAD VERIFICATION"));
 CloseHandle((H)pi[0]);ExitThread(ok?0:4);
}
'''
checks=[]
original=(ROOT/'My Device/DiskA/application/BT/btNeoP.exe').read_bytes()
code=code.replace('ORIGINAL_SIZE',str(len(original))+'u').replace('ORIGINAL_CRC',hex(zlib.crc32(original))+'u')
for name,path,source in [('owner',r'\DiskA\application\BT\btNeoP.exe',ROOT/'analysis/prototypes/bt-owner-bridge/candidate/btNeoP.exe'),('proxy',r'\DiskA\application\BT\ABH.dll',ROOT/'analysis/prototypes/bt-owner-bridge/candidate/ABH.dll'),('original-backup',r'\DiskA3\GMarketRecovery\btNeoP.original-v1.exe',ROOT/'My Device/DiskA/application/BT/btNeoP.exe')]:
 data=source.read_bytes();checks.append(f'if(!verify(L("{path.replace(chr(92),chr(92)*2)}"),{len(data)}u,0x{zlib.crc32(data):08x}u))ok=0;')
for p in OUT.iterdir():
 if p.name=='GMarketRelocate.exe' or p.suffix.lower() not in ('.exe','.dll','.bmp'):continue
 directory=r'\DiskA3\GMarketRecovery' if p.name=='GMarketManage.exe' else (r'\DiskA3\Isv' if p.name=='MatMessage.dll' else r'\DiskA3\GMarket-v2')
 path=directory+chr(92)+p.name
 data=p.read_bytes();checks.append(f'if(!verify(L("{path.replace(chr(92),chr(92)*2)}"),{len(data)}u,0x{zlib.crc32(data):08x}u))ok=0;')
(fixture/'collector.c').write_text(code.replace('CHECKS','\n'.join(checks)))
builder=(HERE/'base/build-exe.py').read_text()
import re
builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M)
builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'")
builder=builder.replace('assert not pe.get_warnings(),pe.get_warnings()',"assert all(w == 'Imported symbols contain entries typical of packed executables.' for w in pe.get_warnings()),pe.get_warnings()")
(fixture/'build.py').write_text(builder)
subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
(fixture/'input.json').write_text(json.dumps([{'at':32,'action':'PENDOWN','x':360,'y':281},{'at':34,'action':'PENUP','x':360,'y':281},{'at':52,'action':'PENDOWN','x':360,'y':261},{'at':54,'action':'PENUP','x':360,'y':261}]))
result=boot.run(tag='gmarket-internal-install',guest_additions=True,application=False,seconds=85,input_script=fixture/'input.json',usb_startup_test_root=share,usb_startup_positive_control=True,capture_frames=True,stop_on_private_exception=True)
console=(ROOT/'analysis/emulator-tools/azera-gmarket-internal-install-console.txt').read_text()
assert (share/'GMarketManage.exe').read_bytes()==(OUT/'GMarketManage.exe').read_bytes(),'Candidate changed during native run'
private_exceptions=[line for line in console.splitlines() if "Exception '" in line and any(name in line for name in ("'GMarketManage.exe'","'AzeraUsbStartupProbe.exe'"))]
passed='GM TEST PASS: RECOVERY AND ALL INTERNAL PAYLOADS VERIFIED' in console and 'GM TEST ORIGINAL BLUETOOTH RESTORE PASS' in console and not result['fatalReported'] and not private_exceptions
diagnostics=[p for p in share.rglob('GMarket-install-*.txt') if str(p) not in previous_diagnostics]
diagnostics_saved=any('RESULT | Installed and verified internally' in p.read_text(encoding='utf-16') for p in diagnostics)
copy_method_verified=any('METHOD: verified USB source + CE CopyFile' in p.read_text(encoding='utf-16') for p in diagnostics)
manual_check_verified=any('RESULT | Manual installation verified' in p.read_text(encoding='utf-16') for p in diagnostics)
passed=passed and diagnostics_saved and copy_method_verified and manual_check_verified
logfolder=OUT/'native-runs'/str(time.time_ns());logfolder.mkdir(parents=True)
shutil.copyfile(ROOT/'analysis/emulator-tools/azera-gmarket-internal-install-console.txt',logfolder/'console.txt')
report={'passed':passed,'physicalCarTested':False,'scope':'Original CE ROM, disposable RAM DiskA/DiskA3, actual manager/filesystem/Toolhelp, verified owner/proxy/backup installation at OEM path, internal scene load and recovery launch, original owner restore via recovery UI','managerSHA256':hashlib.sha256((OUT/'GMarketManage.exe').read_bytes()).hexdigest(),'ownerOriginalRestored':passed,'log':str((logfolder/'console.txt').relative_to(ROOT)),'logSHA256':hashlib.sha256((logfolder/'console.txt').read_bytes()).hexdigest(),'boot':result}
report['installationDiagnosticsSaved']=diagnostics_saved
report['verifiedUSBOwnerCopyMethod']=copy_method_verified
report['manualCopyCheckerVerified']=manual_check_verified
report['installationDiagnostics']=[{'path':str(p),'sha256':hashlib.sha256(p.read_bytes()).hexdigest()} for p in diagnostics]
(OUT/'native-validation.json').write_text(json.dumps(report,indent=2)+'\n')
assert passed,'Native test did not confirm installation; inspect preserved console/screens'
print('Original CE installation passed')

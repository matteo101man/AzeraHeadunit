"""Test actual CE maintenance APIs on disposable RAM DiskA/DiskA3."""
from pathlib import Path
import hashlib,json,re,shutil,subprocess,sys,time
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
OUT=HERE.parent/'GMarket-replacement-v1-candidate'
FIXTURE=ROOT/'analysis/prototypes/usb-startup/gmarket-replacement-maintenance-test'
SHARE=FIXTURE/'share';SHARE.mkdir(parents=True,exist_ok=True)
code=r'''
typedef unsigned int U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)L##s)
extern U32 GetFileAttributesW(const W*);
extern int GetSystemMemoryDivision(U32*,U32*,U32*);
extern U32 SetSystemMemoryDivision(U32);
extern int CreateDirectoryW(const W*,void*);
extern int CopyFileW(const W*,const W*,int);
extern int CreateProcessW(const W*,W*,void*,void*,int,U32,void*,const W*,void*,void*);
extern H FindWindowW(const W*,const W*);
extern int SendMessageW(H,U32,U32,U32);
extern U32 GetTickCount(void);
extern void Sleep(U32);
extern U32 WaitForSingleObject(H,U32);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int WriteFile(H,const void*,U32,U32*,void*);
extern int ReadFile(H,void*,U32,U32*,void*);
extern int FlushFileBuffers(H);
extern int CloseHandle(H);
extern void ExitThread(U32);
static U32 stage=1;
static int samefiles(const W*a,const W*b){unsigned char x[4096],y[4096];U32 nx,ny,i,total=0;H one,two;int ok=1;
 one=CreateFileW(a,0x80000000u,1,0,3,0x80,0);if(one==(H)0xffffffffu)return 0;
 two=CreateFileW(b,0x80000000u,1,0,3,0x80,0);if(two==(H)0xffffffffu){CloseHandle(one);return 0;}
 do{nx=ny=0;if(!ReadFile(one,x,4096,&nx,0)||!ReadFile(two,y,4096,&ny,0)||nx!=ny){ok=0;break;}for(i=0;i<nx;i++)if(x[i]!=y[i])ok=0;total+=nx;if(total>4194304u){ok=0;break;}}while(ok&&nx);
 CloseHandle(one);CloseHandle(two);return ok&&total;
}
static void finish(int pass){const W*label=pass?L("PASS replacement native maintenance"):L("FAIL replacement native maintenance");W text[100];U32 n=0,written;H file;
 text[n++]=0xfeff;while(*label)text[n++]=*label++;text[n++]=' ';text[n++]='0'+stage/10;text[n++]='0'+stage%10;
 file=CreateFileW(L("\\DiskB\\result.txt"),0x40000000u,0,0,2,0x80,0);if(file!=(H)0xffffffffu){WriteFile(file,text,n*2,&written,0);FlushFileBuffers(file);CloseHandle(file);}Sleep(300);ExitThread(pass?0:9);
}
static int action(H window,U32 id,int expected){U32 now;
 SendMessageW(window,0x111,id,0);now=GetTickCount();while(GetTickCount()-now<20000){if(SendMessageW(window,0x8404,0,0)==0)return SendMessageW(window,0x8404,1,0)==expected;Sleep(50);}return 0;
}
void CollectorEntry(void){const W*target=L("\\DiskA3\\GMarket-replacement-v1\\GMarket.exe"),*internal=L("\\DiskA3\\GMarketReplacementRecovery-v1\\GMarketManage.exe");U32 store,ram,page,pi[4]={0},now;H window=0,file;unsigned char changed[4]={1,2,3,4};U32 n;
 stage=1;if(GetFileAttributesW(L("\\DiskA"))!=0xffffffffu||GetFileAttributesW(L("\\DiskA3"))!=0xffffffffu){finish(0);return;}
 if(!GetSystemMemoryDivision(&store,&ram,&page)||page!=4096||ram<8192){finish(0);return;}SetSystemMemoryDivision(store+2048);
 CreateDirectoryW(L("\\DiskA"),0);CreateDirectoryW(L("\\DiskA\\Application"),0);CreateDirectoryW(L("\\DiskA3"),0);
 stage=2;if(!CopyFileW(L("\\DiskB\\FactoryConfig.xml"),L("\\DiskA\\Application\\systemCfg.xml"),1)||!CreateProcessW(L("\\DiskB\\GMarketManage.exe"),0,0,0,0,0,0,0,0,pi)){finish(0);return;}
 now=GetTickCount();while(GetTickCount()-now<10000){window=FindWindowW(L("GMarketReplacementRecovery-v1"),0);if(window)break;Sleep(100);}if(!window){finish(0);return;}
 stage=3;if(!action(window,101,1)||!samefiles(target,L("\\DiskB\\GMarket.exe"))||!samefiles(internal,L("\\DiskB\\GMarketManage.exe"))){finish(0);return;}
 stage=4;SendMessageW(window,0x111,104,0);if(SendMessageW(window,0x8404,2,0)!=0||!samefiles(L("\\DiskA\\Application\\systemCfg.xml"),L("\\DiskB\\FactoryConfig.xml"))){finish(0);return;}
 stage=5;if(!action(window,102,1)||GetFileAttributesW(target)!=0xffffffffu){finish(0);return;}
 stage=6;if(!action(window,101,1)||!samefiles(target,L("\\DiskB\\GMarket.exe"))){finish(0);return;}
 stage=7;if(!action(window,103,1)||GetFileAttributesW(target)!=0xffffffffu||GetFileAttributesW(internal)==0xffffffffu){finish(0);return;}
 file=CreateFileW(target,0x40000000u,0,0,1,0x80,0);if(file==(H)0xffffffffu){finish(0);return;}WriteFile(file,changed,4,&n,0);FlushFileBuffers(file);CloseHandle(file);
 stage=8;if(!action(window,103,0)){finish(0);return;}
 file=CreateFileW(target,0x80000000u,1,0,3,0x80,0);if(file==(H)0xffffffffu){finish(0);return;}ReadFile(file,changed,4,&n,0);CloseHandle(file);if(n!=4||changed[0]!=1||changed[3]!=4){finish(0);return;}
 stage=9;SendMessageW(window,0x111,105,0);if(WaitForSingleObject((H)pi[0],5000)!=0){finish(0);return;}CloseHandle((H)pi[0]);CloseHandle((H)pi[1]);
 if(!CreateProcessW(internal,0,0,0,0,0,0,0,0,pi)){finish(0);return;}now=GetTickCount();window=0;while(GetTickCount()-now<10000){window=FindWindowW(L("GMarketReplacementRecovery-v1"),0);if(window)break;Sleep(100);}if(!window){finish(0);return;}
 stage=10;SendMessageW(window,0x111,105,0);if(WaitForSingleObject((H)pi[0],5000)!=0){finish(0);return;}
 if(!samefiles(L("\\DiskA\\Application\\systemCfg.xml"),L("\\DiskB\\FactoryConfig.xml"))){finish(0);return;}finish(1);
}
'''
(FIXTURE/'collector.c').write_text(code)
builder=(ROOT/'usb-sky-menu/source-local/base/build-exe.py').read_text()
builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M)
builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({SHARE.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("vs=max(vs,bss['sh_addr']+bss['sh_size']-sec['sh_addr'])", "vs=max(vs,bss['sh_addr']+bss['sh_size']-sec['sh_addr']) if bss is not None else vs")
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'")
builder=builder.replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
(FIXTURE/'build.py').write_text(builder)
subprocess.run([sys.executable,str(FIXTURE/'build.py')],check=True,stdout=subprocess.DEVNULL)
expected={name:hashlib.sha256((OUT/name).read_bytes()).hexdigest() for name in ('GMarket.exe','GMarketManage.exe')}
for name in expected:shutil.copyfile(OUT/name,SHARE/name)
shutil.copyfile(ROOT/'My Device/DiskA/application/systemCfg.xml',SHARE/'FactoryConfig.xml')
result_file=SHARE/'result.txt'
if result_file.exists():result_file.rename(SHARE/f'result.previous-{time.time_ns()}.txt')
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
import native_host
host_evidence=native_host.prepare(boot,'maintenance-native-host')
result=boot.run(tag='gmarket-replacement-maintenance',guest_additions=True,application=False,seconds=120,
    usb_startup_test_root=SHARE,usb_startup_positive_control=True,
    private_completion_marker=(result_file,'replacement native maintenance'))
passed=result.get('stoppedOnPrivateCompletion',False) and result_file.read_text(encoding='utf-16').startswith('PASS') and not result['fatalReported']
console=ROOT/'analysis/emulator-tools/azera-gmarket-replacement-maintenance-console.txt'
text=console.read_text(errors='replace');exceptions=[line for line in text.splitlines() if "Exception '" in line and "'GMarketManage.exe'" in line]
passed=passed and not exceptions and all(hashlib.sha256((OUT/name).read_bytes()).hexdigest()==value and hashlib.sha256((SHARE/name).read_bytes()).hexdigest()==value for name,value in expected.items())
report={'passed':passed,'nativeHost':host_evidence,'scope':'Original-ROM CE file staging/readback, independent recovery manager, config backup, quarantine, repair, exact uninstall, unknown-file preservation, activation lock',
    'physicalCarTested':False,'fullFactoryRollbackTested':False,'startupTakeoverEnabled':False,
    'managerSHA256':expected['GMarketManage.exe'],'appSHA256':expected['GMarket.exe'],
    'privateExceptions':exceptions,'boot':result}
shutil.copyfile(console,OUT/'maintenance-native-console.txt')
(OUT/'maintenance-native-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({'passed':passed,'physicalCarTested':False},indent=2))
if not passed:raise SystemExit(1)

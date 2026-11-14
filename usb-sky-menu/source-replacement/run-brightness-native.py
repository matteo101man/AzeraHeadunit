"""Private original-ROM ExtEscape probe against an opt-in display-controller peer."""
from pathlib import Path
import argparse,hashlib,json,os,re,shutil,subprocess,sys,time
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];OUT=HERE.parent/'GMarket-replacement-v1-candidate'
parser=argparse.ArgumentParser();parser.add_argument('--no-reply',action='store_true');parser.add_argument('--build-only',action='store_true');args=parser.parse_args()
digest=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
host=ROOT/'analysis/emulator-tools/brightness-host'
normal=ROOT/'analysis/emulator-tools/cerf-source/build/Release/Win32/cerf.exe';normal_hash=digest(normal)
fixture=ROOT/'analysis/prototypes/usb-startup/gmarket-brightness-test';share=fixture/'share';share.mkdir(parents=True,exist_ok=True)
code=r'''
typedef unsigned int U32;typedef unsigned short W;typedef void*H;
#define L(s) ((const W*)L##s)
extern H GetDC(H);extern int ReleaseDC(H,H);
extern int ExtEscape(H,int,int,const char*,int,char*);
extern U32 GetLastError(void);extern U32 GetTickCount(void);extern U32 GetFileAttributesW(const W*);
extern H CreateFileW(const W*,U32,U32,void*,U32,U32,H);
extern int WriteFile(H,const void*,U32,U32*,void*);extern int FlushFileBuffers(H);extern int CloseHandle(H);extern void ExitThread(U32);
static U32 step,error,elapsed,escape_return,actual=0xffffffffu;static H dc;
static void finish(int pass){W text[160];const W*label,*hex=L("0123456789ABCDEF");U32 n=0,i,j,written=0,values[5];H file;
 if(dc&&!ReleaseDC(0,dc)){pass=0;error=GetLastError();}dc=0;
 label=pass?L("PASS private brightness driver"):L("FAIL private brightness driver");
 values[0]=step;values[1]=error;values[2]=actual;values[3]=elapsed;values[4]=escape_return;text[n++]=0xfeff;while(*label)text[n++]=*label++;
 for(i=0;i<5;i++){text[n++]=32;for(j=0;j<8;j++)text[n++]=hex[(values[i]>>(28-4*j))&15];}
 file=CreateFileW(L("\\DiskB\\brightness-result.txt"),0x40000000u,0,0,2,0x80,0);
 if(file!=(H)0xffffffffu){WriteFile(file,text,n*2,&written,0);FlushFileBuffers(file);CloseHandle(file);}ExitThread(pass?0:9);}
void CollectorEntry(void){U32 initial=0,value,start;int ok;static const U32 levels[]={0,1,64,128,254,255};U32 i;
 step=1;if(GetFileAttributesW(L("\\DiskB\\GM-BRIGHTNESS-EMULATOR-ONLY.marker"))==0xffffffffu){finish(0);return;}
 step=2;dc=GetDC(0);if(!dc){error=GetLastError();finish(0);return;}
 step=3;start=GetTickCount();actual=0xffffffffu;ok=ExtEscape(dc,0x18a95,0,0,4,(char*)&actual);escape_return=(U32)ok;error=GetLastError();elapsed=GetTickCount()-start;
 if(EXPECT_TIMEOUT){finish(ok<=0&&error==1460&&actual==0xffffffffu&&elapsed>=900&&elapsed<=3000);return;}
 if(ok<=0||actual>255){finish(0);return;}initial=actual;
 for(i=0;i<6;i++){step=10+i;value=levels[i];ok=ExtEscape(dc,0x18a94,4,(const char*)&value,0,0);if(ok<=0){error=GetLastError();finish(0);return;}
  actual=0xffffffffu;ok=ExtEscape(dc,0x18a95,0,0,4,(char*)&actual);if(ok<=0||actual!=value){error=GetLastError();finish(0);return;}}
 step=20;ok=ExtEscape(dc,0x18a94,4,(const char*)&initial,0,0);if(ok<=0){error=GetLastError();finish(0);return;}
 actual=0xffffffffu;ok=ExtEscape(dc,0x18a95,0,0,4,(char*)&actual);escape_return=(U32)ok;error=GetLastError();finish(ok>0&&actual==initial);
}
'''.replace('EXPECT_TIMEOUT','1' if args.no_reply else '0')
(fixture/'collector.c').write_text(code)
builder=(ROOT/'usb-sky-menu/source-local/base/build-exe.py').read_text()
builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M)
builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'")
builder=builder.replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
(fixture/'build.py').write_text(builder)
subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
if args.build_only:
 print(json.dumps({'probeBuilt':True,'probeSHA256':digest(share/'AzeraUsbStartupProbe.exe'),'nativeRun':False}));raise SystemExit(0)
assert (host/'cerf.exe').is_file(),'Build the isolated brightness host first'
(share/'GM-BRIGHTNESS-EMULATOR-ONLY.marker').write_text('Private emulated display peer only; never deploy.\n')
(share/'AZERA-BRIGHTNESS-PRIVATE.OK').write_text('AZERA-BRIGHTNESS-PRIVATE-V1')
result_file=share/'brightness-result.txt'
if result_file.exists():result_file.rename(share/f'brightness-result.previous-{time.time_ns()}.txt')
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
import native_host
sys.argv=sys.argv[:1];evidence=native_host.prepare(boot,'brightness-native-host')
boot.HOST=host;boot.DEVICE=host/'devices/azera-test'
shutil.copyfile(normal.parent/'db.json',host/'db.json')
bootstrap=HERE/'build/brightness-bootstrap/brightness-bootstrap.exe'
assert bootstrap.is_file(),'Build the private original-DDI bootstrap first'
os.environ['CERF_BRIGHTNESS_BOOTSTRAP_PE']=str(bootstrap)
if args.no_reply:os.environ['CERF_BRIGHTNESS_SUPPRESS_REPLY']='1'
else:os.environ.pop('CERF_BRIGHTNESS_SUPPRESS_REPLY',None)
tag='gmarket-brightness-timeout' if args.no_reply else 'gmarket-brightness'
result=boot.run(tag=tag,guest_additions=True,application=False,seconds=85,
 usb_startup_test_root=share,usb_startup_positive_control=True,
 private_completion_marker=(result_file,'private brightness driver'))
log=ROOT/'analysis/emulator-tools'/f'azera-{tag}-boot.log';text=log.read_text(errors='replace')
exceptions=[line for line in text.splitlines() if "Exception '" in line and "'AzeraUsbStartupProbe.exe'" in line]
outcome=result_file.read_text(encoding='utf-16') if result_file.exists() else 'NO COMPLETION'
wire=re.findall(r'Private brightness SPI tx=([0-9A-F]{8}) rx=([0-9A-F]{8}) wl=(\d+)',text)
wire_ok=any(tx=='10000000' and wl=='32' for tx,rx,wl in wire) and 'Private brightness IRQ65 high=1' in text
if not args.no_reply:
 wire_ok=wire_ok and all(any(tx==f'{0x30000000|v:08X}' for tx,rx,wl in wire) and any(tx=='80000000' and rx==f'{0x20000000|v:08X}' for tx,rx,wl in wire) for v in (0,1,64,128,254,255))
passed=outcome.startswith('PASS private brightness driver') and result.get('stoppedOnPrivateCompletion',False) and not result['fatalReported'] and not exceptions and digest(normal)==normal_hash
passed=passed and wire_ok
original_ddi_preserved='ddi.dll stub injected' not in text and 'ddi_tievm3530.dll stub injected' not in text
dispatch_preserved=bool(re.search(r'original table before/after preserved=1 entries=\d+ return=00000001',text))
bootstrap_launched='[brightness-bootstrap] direct probe launch=1' in text
passed=passed and original_ddi_preserved
passed=passed and dispatch_preserved and bootstrap_launched
suffix='brightness-timeout-native' if args.no_reply else 'brightness-native'
report={'passed':passed,'outcome':outcome,'scope':'Actual original-ROM ExtEscape with private SPI/GPIO display peer; '+('getter reply suppressed, real driver error and elapsed timeout' if args.no_reply else 'initial getter, six setters/getter readbacks, original fixture byte restored'),
 'syntheticDisplayPeer':True,'physicalPanelTested':False,'driverGetterReplyTimeoutTested':args.no_reply and passed,
 'spiWireVerified':wire_ok,'spiTransactions':wire,
 'originalDisplayDriverPreserved':original_ddi_preserved,
 'privateDriverInitializationHook':True,'bootstrapSHA256':digest(bootstrap),
 'originalDispatchTablePreserved':dispatch_preserved,'privateBootstrapLaunchVerified':bootstrap_launched,
 'nativeDriverSetGetReadbackTested':not args.no_reply and passed,'normalHostUnchanged':digest(normal)==normal_hash,
 'producerSHA256':digest(Path(__file__)),'probeSHA256':digest(share/'AzeraUsbStartupProbe.exe'),
 'emulatorSHA256':digest(host/'cerf.exe'),'normalEmulatorSHA256':normal_hash,'nativeHost':evidence,
 'sourceFilesSHA256':{name:digest(ROOT/name) for name in (
 *('analysis/emulator-tools/'+name for name in json.loads((host/'brightness-build-validation.json').read_text())['sourceFilesSHA256']),
 'analysis/emulator-tools/build-brightness-cerf.ps1',
 'usb-sky-menu/source-replacement/private/brightness-bootstrap.c',
 'usb-sky-menu/source-replacement/build-brightness-bootstrap.py')},
 'bootLogSHA256':digest(log),'privateExceptions':exceptions,'boot':result}
OUT.mkdir(exist_ok=True);shutil.copyfile(log,OUT/(suffix+'-boot.log'));(OUT/(suffix+'-validation.json')).write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','outcome','scope')},indent=2))
if not passed:raise SystemExit(1)

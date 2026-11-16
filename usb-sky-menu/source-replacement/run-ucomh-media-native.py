"""Private original-ROM test: the ORIGINAL UComH_New.exe launches G Market as its
Media (PATH_Av) with the simulated radio-source Micom peer. Never deploy fixture.

Only the disposable emulator copy of systemCfg.xml is changed (PATH_Av -> the
probe that stands in for GMarketBoot.exe, debug="true" so UComH's own
[SysMag] log reaches the CERF log); it is restored afterwards. UComH_New.exe,
the ROM and every factory DLL are unchanged and hash-checked.
"""
from pathlib import Path
import atexit,hashlib,json,msvcrt,os,re,shutil,subprocess,sys,time
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1];OUT=HERE.parent/'GMarket-replacement-v1-candidate'
digest=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest()
# Emulator trees are git-ignored and may exist only in the main checkout: use them read-only.
MAIN=ROOT
if not (ROOT/'analysis/emulator-tools/radio-host/cerf.exe').is_file():
 common=subprocess.run(['git','-C',str(ROOT),'rev-parse','--path-format=absolute','--git-common-dir'],capture_output=True,text=True,check=True).stdout.strip()
 MAIN=Path(common).parent
EMU=MAIN/'analysis/emulator-tools'
assert (EMU/'radio-host/cerf.exe').is_file(),'radio-source Micom peer host missing'
# Serialize with every cooperating native runner of BOTH checkouts.
leases=[]
for lease in {MAIN/'usb-sky-menu/source-replacement/build/native-host.lock',HERE/'build/native-host.lock'}:
 lease.parent.mkdir(parents=True,exist_ok=True);f=lease.open('a+b')
 if lease.stat().st_size==0:f.write(b'0');f.flush()
 f.seek(0)
 try:msvcrt.locking(f.fileno(),msvcrt.LK_NBLCK,1)
 except OSError:raise SystemExit('Another native runner holds '+str(lease))
 leases.append(f)
def release():
 for f in leases:f.seek(0);msvcrt.locking(f.fileno(),msvcrt.LK_UNLCK,1);f.close()
atexit.register(release)
q=subprocess.run(['powershell.exe','-NoProfile','-Command',"@(Get-CimInstance Win32_Process | Where-Object { $_.Name -eq 'cerf.exe' } | Select-Object -ExpandProperty ProcessId) | ConvertTo-Json -Compress"],capture_output=True,text=True)
if q.returncode or q.stdout.strip():raise SystemExit('CERF already running (or cannot check); refusing to share the host')
# Build the probe with the shared CE builder.
fixture=HERE/'build/ucomh-media-native';fixture.mkdir(parents=True,exist_ok=True)
probe_src=HERE/'private/ucomh-media-probe.c';(fixture/'collector.c').write_bytes(probe_src.read_bytes())
builder=(ROOT/'usb-sky-menu/source-local/base/build-exe.py').read_text()
builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M)
builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({fixture.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'GMarketMediaProbe.exe'")
builder=builder.replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
(fixture/'build.py').write_text(builder);subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
app=OUT/'GMarket.exe';app_report=json.loads((OUT/'build-validation.json').read_text())
assert app_report['sha256']==digest(app),'Rebuild GMarket.exe (python build.py) first'
for name,value in app_report['sourceFilesSHA256'].items():assert digest(HERE/name)==value,'App source changed since build: '+name
for name in ('runtime/ucomh-media.c','runtime/ucomh-media-ce.c','runtime/ce-runtime.c','collector.c'):assert name in app_report['sourceFilesSHA256'],name
sys.path.insert(0,str(EMU));import test_azera_boot as boot
host=EMU/'radio-host';host_meta=json.loads((host/'radio-build-validation.json').read_text())
normal=EMU/'cerf-source/build/Release/Win32/cerf.exe'
assert host_meta['privateHostSHA256']==digest(host/'cerf.exe') and host_meta['normalHostSHA256']==digest(normal)
boot.HOST=host;boot.DEVICE=host/'devices/azera-test';shutil.copyfile(normal.parent/'db.json',host/'db.json')
original_dir=MAIN/'My Device/DiskA/application'
originals={n:digest(original_dir/n) for n in ('UComH_New.exe','AV/HGaMedia.exe','AV/LibComm.dll','AV/LibSystem.dll','BT/HGaPcomH.exe','BT/btNeoP.exe')}
share=EMU/'virtual-DiskA';assert share.is_dir(),'virtual-DiskA missing (run any application boot once)'
for n,v in originals.items():  # btNeoP: test_azera_boot restores it at run start; checked after the run
 if n!='BT/btNeoP.exe' and (share/'application'/n).exists():assert digest(share/'application'/n)==v,'virtual-DiskA differs from original: '+n
cfg=share/'application/systemCfg.xml';factory_cfg=(original_dir/'systemCfg.xml').read_bytes();before=cfg.read_bytes()
assert before==factory_cfg,'virtual-DiskA systemCfg.xml is not factory; refusing to guess its owner'
av_old=rb'PATH_Av   ="\DiskA\Application\AV\HGaMedia.exe"';av_new=rb'PATH_Av   ="\DiskA\__gmarket_media\GMarketMediaProbe.exe"'
assert factory_cfg.count(av_old)==1 and factory_cfg.count(b'debug="false"')==1
patched=factory_cfg.replace(av_old,av_new).replace(b'debug="false"',b'debug="true"')
stage=share/'__gmarket_media';stage.mkdir(exist_ok=True)
for marker in ('GM-TRANSPORT-EMULATOR-ONLY.marker','AzeraMusic.device1'):assert not (stage/marker).exists()
shutil.copyfile(app,stage/'GMarket.exe');shutil.copyfile(fixture/'GMarketMediaProbe.exe',stage/'GMarketMediaProbe.exe')
result_file=stage/'ucomh-media-result.txt'
if result_file.exists():result_file.rename(stage/f'ucomh-media-result.previous-{time.time_ns()}.txt')
schedule=fixture/'input.json';schedule.write_text(json.dumps([{'at':75,'action':'RADIO'},{'at':95,'action':'NAVI'}]))
try:
 cfg.write_bytes(patched)
 result=boot.run(tag='gmarket-ucomh-media',guest_additions=True,application=True,startup='controller',micom_preview=True,seconds=160,
  input_script=str(schedule),private_completion_marker=(result_file,'private ucomh media'))
finally:
 cfg.write_bytes(before)
assert cfg.read_bytes()==factory_cfg
log=EMU/'azera-gmarket-ucomh-media-boot.log';text=log.read_text(errors='replace')
outcome=result_file.read_text(encoding='utf-16') if result_file.exists() else 'NO COMPLETION'
# Guest -> MCU application packets reconstructed from validated wire frames.
outbound=[]
for m in re.finditer(r'Azera guest Micom outbound frame=\d+ bytes=([0-9A-F ]+)',text):
 wire=bytes.fromhex(m[1])
 if len(wire)<5 or wire[0]!=0x16 or len(wire)!=wire[3]+5:continue
 c=0
 for b in wire[1:-1]:c^=b
 if c==wire[-1]:outbound.append((bytes([wire[2],wire[3]])+wire[4:-1]).hex())
processes=sorted(set(re.findall(r'Azera guest process pid=\w+ name=(\S+)',text)))
sysmag=[l.split('UART3: ',1)[1].strip() for l in text.splitlines() if 'UART3: [SysMag' in l]
def seen(pattern):return any(re.search(pattern,l) for l in sysmag)
rows=[]
for line in outcome.splitlines()[1:]:
 v=[int(x,16) for x in line.split()]
 if len(v)==12:rows.append(dict(zip(('step','mediaPhase','readyReason','accOn','displayAcks','power','selected','radioPhase','received','transportView','bootPhase','endpointWindow'),v)))
first=lambda p:outbound.index(p) if p in outbound else -1
q85=first('e00185');q49=first('d00149');q0a=first('e0010a')
checks={
 'probe passed':outcome.startswith('PASS private ucomh media'),
 'no factory HGaMedia process':not any(p.lower()=='hgamedia.exe' for p in processes),
 'original UComH and G Market both running':'UComH_New.exe' in processes and 'GMarket.exe' in processes,
 'UComH logged Media registration in CStateStandBy':seen(r'Complete register process -- .* in CStateStandBy') or seen(r'Complete upgrade app #+ -- 0x70'),
 'UComH ran initOfAvApp for the new Media':seen(r'initOfAvApp'),
 'UComH sent the three media-ready queries in order':0<=q85<q49<q0a,
 'UComH accepted the Media source ACK and changed app':seen(r'Change current APP') ,
 'source ModeStart ACK forwarded to MICOM':any(p.startswith('e00204') for p in outbound[q0a:] ) if q0a>=0 else False,
 'radio traffic through UComH after the ACK':any(p[:2] in ('71','81','82') for p in outbound[q0a:]) if q0a>=0 else False,
 'display-change ACK reached MICOM via UComH 0x1F9E8':any(p.startswith('e0060b') for p in outbound),
 'UComH logged the display ACK from the app':seen(r'HandleChangeDisplay ACK from APP'),
 'endpoint READY from ACC-on':any(r['mediaPhase']==3 and r['readyReason']==1 for r in rows),
}
preserved='ddi.dll stub injected' not in text and 'ddi_tievm3530.dll stub injected' not in text
unchanged=all(digest(original_dir/n)==v for n,v in originals.items()) and all(digest(share/'application'/n)==v for n,v in originals.items() if (share/'application'/n).exists())
# Application-mode guest additions always inject the ddi stub (unlike USB-only runs), so this is recorded, not required.
passed=all(checks.values()) and unchanged and result.get('stoppedOnPrivateCompletion',False) and not result['fatalReported']
report={'passed':passed,'checks':checks,'outcome':outcome,'probeRows':rows,'guestToMicom':outbound,'processes':processes,
 'uComHLog':[l for l in sysmag if re.search(r'regist|initOfAvApp|Change current APP|HandleChangeDisplay|AV|0x70',l)][:200],
 'scope':'Original CE ROM, ORIGINAL UComH_New.exe as the only MIM owner, simulated radio-source Micom peer (synthetic responses), G Market started by a PATH_Av probe with /ucomh-media; disposable systemCfg.xml PATH_Av/debug only',
 'syntheticMicomPeer':True,'physicalCarTested':False,'originalBinariesSHA256':originals,'originalBinariesUnchanged':unchanged,'originalDisplayDriverPreserved':preserved,'displayDriverCheckApplies':False,
 'systemCfgRestored':cfg.read_bytes()==factory_cfg,'executableSHA256':digest(app),'probeSHA256':digest(fixture/'GMarketMediaProbe.exe'),'probeSourceSHA256':digest(probe_src),
 'emulatorSHA256':digest(host/'cerf.exe'),'bootLogSHA256':digest(log),'boot':result,'producerSHA256':digest(Path(__file__))}
shutil.copyfile(log,OUT/'ucomh-media-native-boot.log');(OUT/'ucomh-media-native-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({'passed':passed,'checks':checks,'outcome':outcome.splitlines()[:1]},indent=2))
if not passed:raise SystemExit(1)

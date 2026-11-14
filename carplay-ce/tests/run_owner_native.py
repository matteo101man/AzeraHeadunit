"""Production device owner in actual CE: three unplug/reconnect cycles."""
from pathlib import Path
import argparse,hashlib,json,os,re,shutil,struct,subprocess,sys,time
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;TOOLS=ROOT/'analysis/emulator-tools';HOST=TOOLS/'carplay-host';BUILD=HERE/'build/owner-tests';BUILD.mkdir(parents=True,exist_ok=True)
parser=argparse.ArgumentParser();parser.add_argument('--stock',action='store_true');parser.add_argument('--dma-fix',action='store_true');args,rest=parser.parse_known_args();sys.argv=sys.argv[:1]+rest
assert not (args.stock and args.dma_fix)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
meta_path=HERE/'build/usbd-detach-fix/build.json';meta=json.loads(meta_path.read_text());host_meta=json.loads((HOST/'build-validation.json').read_text());assert host_meta['passed'] and sha(HOST/'cerf.exe')==host_meta['privateHostSHA256']
assert all(sha(TOOLS/name)==digest for name,digest in host_meta['inputSHA256'].items())
rom=HERE/('build/hcd-short-fix/emulator-only-short-fix.nb0' if args.stock else 'build/usbd-detach-fix/emulator-only-detach-fix.nb0');expected=meta['baseROM_SHA256'] if args.stock else meta['privateROM_SHA256'];assert sha(rom)==expected
if args.dma_fix:
 fix_meta_path=HERE/'build/hcd-abort-fix/build.json';fix_meta=json.loads(fix_meta_path.read_text());rom=HERE/'build/hcd-abort-fix/emulator-only-abort-fix.nb0';expected=fix_meta['privateROM_SHA256'];assert sha(rom)==expected
fixture=ROOT/'analysis/prototypes/usb-startup'/('owner-'+('stock-' if args.stock else 'reconnect-')+str(time.time_ns()));share=fixture/'share';share.mkdir(parents=True);pins={}
def pin(p):pins[str(p.relative_to(ROOT))]=sha(p)
def expand(p):
 pin(p);return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1] if (p.parent/m[1]).is_file() else HERE/m[1]),p.read_text(),flags=re.M)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
available={e.name for e in pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll')).DIRECTORY_ENTRY_EXPORT.symbols if e.name}
def make(source,template,output,dll=False):
 pin(template);folder=fixture/('dll' if dll else 'exe');folder.mkdir();(folder/'collector.c').write_text(source)
 code=template.read_text();code=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',code,flags=re.M);code=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r});OUT.mkdir(exist_ok=True)',code,flags=re.M)
 code=code.replace("SRC/'plugin.c'","SRC/'collector.c'").replace("exe=OUT/'AzeraCollector.exe'",f'exe=OUT/{output!r}').replace("exe=OUT/'MatMessage.dll'",f'exe=OUT/{output!r}')
 code=code.replace('.data : { *(.data*) }','.data : { LONG(0); *(.data*) }').replace("vs=max(vs,bss['sh_addr']+bss['sh_size']-sec['sh_addr'])","vs=max(vs,bss['sh_addr']+bss['sh_size']-sec['sh_addr']) if bss else vs")
 code=re.sub(r'^assert not .*pe\.get_warnings.*$',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()",code,flags=re.M)
 code=re.sub(r'^\(SRC\.parent/[^\n]*\)\.write_text.*$',lambda _:"(SRC/'packer-validation.json').write_text(json.dumps(report,indent=2)+'\\n')",code,flags=re.M)
 if dll:code=code.replace('MatM_WndProc','USBDeviceAttach').replace('MatMessage.dll',output)
 (folder/'build.py').write_text(code);r=subprocess.run([sys.executable,str(folder/'build.py')],capture_output=True);assert r.returncode==0,r.stderr.decode(errors='replace')[-6000:]
 pe=pefile.PE(str(share/output));assert all(i.name in available for d in pe.DIRECTORY_ENTRY_IMPORT for i in d.imports)
 if dll:assert [e.name for e in pe.DIRECTORY_ENTRY_EXPORT.symbols]==[b'USBDeviceAttach']
 pin(share/output)
make(expand(HERE/'tests/ce-owner-client.c'),ROOT/'usb-sky-menu/source-safe-loader/build-plugin.py','AzeraOwnerLab.dll',True)
make(expand(HERE/'tests/ce-owner-native.c'),ROOT/'usb-sky-menu/source-local/base/build-exe.py','AzeraUsbStartupProbe.exe')
(share/'OWNER-LAB.marker').write_text('Private synthetic device owner lifecycle probe only. Never deploy.\n')
private=fixture/'private.nb0';shutil.copyfile(rom,private)
for p in [rom,private,meta_path,Path(__file__),TOOLS/'test_azera_boot.py',HOST/'cerf.exe',HOST/'build-validation.json',ROOT/'analysis/firmware/original-os.nb0']:pin(p)
if args.dma_fix:pin(fix_meta_path)
sys.path.insert(0,str(TOOLS));import test_azera_boot as boot
boot.HOST=HOST;boot.DEVICE=HOST/'devices/azera-test';sys.path.insert(0,str(ROOT/'usb-sky-menu/source-replacement'));import native_host
host=native_host.prepare(boot,'owner-native-host');pin(Path(native_host.__file__))
assert 'AZERA_CP_USB_CONTROL' not in os.environ;os.environ['AZERA_CP_USB_CONTROL']=str(share/'usb-control.bin')
try:result=boot.run(tag='owner',guest_additions=True,application=False,seconds=145,usb_startup_test_root=share,usb_startup_positive_control=True,private_rom_image=private,private_completion_marker=(share/'owner-result.txt','native owner reconnect probe complete'))
finally:os.environ.pop('AZERA_CP_USB_CONTROL',None)
def words(name):
 p=share/name;raw=p.read_bytes() if p.is_file() else b'';return list(struct.unpack('<32I',raw)) if len(raw)==128 else [0]*32
info=words('owner-info.bin');ready=[words('owner-ready-'+str(i)+'.bin') for i in range(1,4)];removed=[words('owner-removed-'+str(i)+'.bin') for i in range(1,4)];final=words('owner-final.bin')
pool=[words('owner-pool-before-'+str(i)+'.bin') for i in range(1,4)]
log=TOOLS/'azera-owner-boot.log';lines=log.read_text(errors='replace').splitlines();start=next((i for i,s in enumerate(lines) if 'Azera legacy autorun queued entry=0' in s),None);exceptions=[s for s in lines[start:] if "Exception '" in s] if start is not None else ['Missing dispatch boundary']
stable=all(sha(ROOT/name)==digest for name,digest in pins.items());scope_ok=all(info[i]==1 for i in range(2,15)) and final[2:7]==[3,1,1,1,1]
if args.stock:scope_ok=all(info[i]==1 for i in [2,3,4,13,14]) and not any(info[5:13]) and all(not any(row) for row in ready+removed)
if args.dma_fix:scope_ok=scope_ok and all(p[4:9]==[94208,94208,1,0,0] and p[9]==0 for p in pool) and final[7:11]==[94208,94208,0,0]
passed=info[:2]==[0x4e4f5a41,1] and scope_ok and stable and not exceptions and result['stoppedOnPrivateCompletion'] and not result['fatalReported'] and result['romSha256']==expected and result['originalROMSha256']==meta['originalROM_SHA256']
report=dict(passed=bool(passed),stockGuardRefusal=args.stock,dmaAbortFix=args.dma_fix,run=str(fixture),results=info,ready=ready,removed=removed,poolBefore=pool,final=final,boot=result,host=host,sourceSHA256=pins,stableBytesVerified=stable,postDispatchExceptions=exceptions,originalROMImportsVerified=True,productionOwnerNativeTested=not args.stock,reconnectCycles=0 if args.stock else 3,normalAppIntegrated=False,receiverProtocolInThisProof=False,physicalPhoneTested=False,nativeCarPlaySessionEstablished=False,scope='Production CE device/module/worker owner and production IO/USBD lifetime adapters. Synthetic USB bulk reads, actual CE notifications, worker join and per-device resource cleanup across three connections. A test-only broker pin in the USB host process holds the same DLL instance across cycles, then releases after the third callback so actual module unload exercises final mutex disposal. No full receiver protocol or actual phone session.')
shutil.copyfile(log,fixture/'boot.log');(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(BUILD/('native-dma-fix-validation.json' if args.dma_fix else 'native-stock-validation.json' if args.stock else 'native-validation.json')).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['boot','host','sourceSHA256','ready','removed','poolBefore']},indent=2));assert passed

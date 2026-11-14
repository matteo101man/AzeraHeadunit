"""Pending USB transfer unplug in disposable CE, stock vs early-notify USBD.
No physical passthrough. This tests callback teardown, not a polling owner yet.
"""
from pathlib import Path
import argparse,hashlib,json,os,re,shutil,struct,subprocess,sys,time
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;TOOLS=ROOT/'analysis/emulator-tools';BUILD=HERE/'build/usbd-detach-fix';HOST=TOOLS/'carplay-host'
parser=argparse.ArgumentParser();parser.add_argument('--early',action='store_true');parser.add_argument('--polling',action='store_true');parser.add_argument('--adapter',action='store_true');args,rest=parser.parse_known_args();sys.argv=sys.argv[:1]+rest
assert not args.polling or args.early,'Concurrent polling requires verified early notification'
assert not args.adapter or (args.early and not args.polling),'Adapter requires early notification and its own polling worker'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
meta=json.loads((BUILD/'build.json').read_text());host_meta=json.loads((HOST/'build-validation.json').read_text())
assert host_meta['passed'] and sha(HOST/'cerf.exe')==host_meta['privateHostSHA256']
assert all(sha(TOOLS/name)==digest for name,digest in host_meta['inputSHA256'].items())
rom=BUILD/'emulator-only-detach-fix.nb0' if args.early else HERE/'build/hcd-short-fix/emulator-only-short-fix.nb0'
expected=meta['privateROM_SHA256'] if args.early else meta['baseROM_SHA256'];assert sha(rom)==expected
fixture=ROOT/'analysis/prototypes/usb-startup'/('usbd-detach-'+('early-' if args.early else 'stock-')+str(time.time_ns()));share=fixture/'share';share.mkdir(parents=True)
pins={}
def pin(p):pins[str(p.relative_to(ROOT))]=sha(p)
def expand(p):
 pin(p)
 return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1] if (p.parent/m[1]).is_file() else HERE/m[1]),p.read_text(),flags=re.M)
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
 (folder/'build.py').write_text(code);process=subprocess.run([sys.executable,str(folder/'build.py')],capture_output=True);assert process.returncode==0,process.stderr.decode(errors='replace')[-6000:]
 pe=pefile.PE(str(share/output));assert all(i.name in available for d in pe.DIRECTORY_ENTRY_IMPORT for i in d.imports)
 if dll:assert [e.name for e in pe.DIRECTORY_ENTRY_EXPORT.symbols]==[b'USBDeviceAttach']
 pin(share/output)
make(('#define CP_DETACH_ADAPTER_LAB 1\n' if args.adapter else '')+('#define CP_DETACH_POLLING_LAB 1\n' if args.polling else '')+expand(HERE/'tests/ce-detach-client.c'),ROOT/'usb-sky-menu/source-safe-loader/build-plugin.py','AzeraDetachLab.dll',True)
make(expand(HERE/'tests/ce-detach-native.c'),ROOT/'usb-sky-menu/source-local/base/build-exe.py','AzeraUsbStartupProbe.exe')
(share/'DETACH-LAB.marker').write_text('Private synthetic pending-transfer unplug only. Never install.\n')
private=fixture/'private.nb0';shutil.copyfile(rom,private)
for p in [rom,private,BUILD/'build.json',Path(__file__),TOOLS/'test_azera_boot.py',HOST/'cerf.exe',HOST/'build-validation.json',ROOT/'analysis/firmware/original-os.nb0']:pin(p)
assert sha(private)==expected
sys.path.insert(0,str(TOOLS));import test_azera_boot as boot
boot.HOST=HOST;boot.DEVICE=HOST/'devices/azera-test'
sys.path.insert(0,str(ROOT/'usb-sky-menu/source-replacement'));import native_host
host=native_host.prepare(boot,'usbd-detach-native-host');pin(Path(native_host.__file__))
assert 'AZERA_CP_USB_CONTROL' not in os.environ
os.environ['AZERA_CP_USB_CONTROL']=str(share/'usb-control.bin')
try:result=boot.run(tag='usbd-detach',guest_additions=True,application=False,seconds=110,usb_startup_test_root=share,usb_startup_positive_control=True,private_rom_image=private,private_completion_marker=(share/'detach-result.txt','native USBD detach probe complete'))
finally:os.environ.pop('AZERA_CP_USB_CONTROL',None)
def words(name):
 p=share/name;raw=p.read_bytes() if p.is_file() else b'';return list(struct.unpack('<32I',raw)) if len(raw)==128 else [0]*32
info=words('detach-info.bin');ready=words('detach-ready.bin');observed=words('detach-observed.bin')
log=TOOLS/'azera-usbd-detach-boot.log';lines=log.read_text(errors='replace').splitlines();start=next((i for i,s in enumerate(lines) if 'Azera legacy autorun queued entry=0' in s),None)
exceptions=[s for s in lines[start:] if "Exception '" in s] if start is not None else ['Missing dispatch boundary']
stable=all(sha(ROOT/name)==digest for name,digest in pins.items())
common=info[:2]==[0x45525a41,1] and all(info[i]==1 for i in range(2,10)) and ready[:2]==[0x44555a41,1] and all(ready[i]==1 for i in range(2,9)) and all(observed[i]==1 for i in [9,21,22,24,30])
variant=(observed[10:13]==[0x70695053,0x6e725453,1] and all(observed[i]==1 for i in [15,16,18,25,27]) and observed[28:30]==[0xdeaddead,0xdeaddead]) if args.early else (observed[10]==0xdeaddead and all(observed[i]==0 for i in [11,12,18,19,20,25,27,28,29]))
variant=variant and (observed[26]>0 if args.polling else observed[26]==0)
if args.adapter:variant=variant and observed[17]==observed[23]==6 and observed[19:21]==[1,1] and observed[31]==1
passed=common and variant and stable and not exceptions and result['stoppedOnPrivateCompletion'] and not result['fatalReported'] and result['romSha256']==expected and result['originalROMSha256']==meta['originalROM_SHA256']
report=dict(passed=bool(passed),earlyNotify=args.early,concurrentPolling=args.polling,productionIOAdapter=args.adapter,run=str(fixture),results=info,ready=ready,observed=observed,boot=result,host=host,sourceSHA256=pins,stableBytesVerified=stable,postDispatchExceptions=exceptions,originalROMImportsVerified=True,pendingTransferAtUnplug=bool(ready[8]),callbackTeardownTested=True,pollingWorkerOwnershipTested=args.polling or args.adapter,productionReceiverOwnerTested=False,physicalUnplugTested=False,nativeCarPlaySessionEstablished=False,scope='Actual CE USBD and HCD execution with synthetic pending bulk transfer and host unplug. Optional production CE IO adapter hands off its pending read via quiesce; native callback joins the worker and retires it with the guarded lifetime adapter. The enclosing DLL remains a private probe, not yet the production receiver owner.')
shutil.copyfile(log,fixture/'boot.log');(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(BUILD/('native-adapter-validation.json' if args.adapter else 'native-polling-validation.json' if args.polling else 'native-early-validation.json' if args.early else 'native-original-validation.json')).write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k not in ['boot','host','sourceSHA256']},indent=2));assert passed

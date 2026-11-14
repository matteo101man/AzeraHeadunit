"""Actual standalone host/start/stop binaries on the unmodified CE ROM."""
from pathlib import Path
import hashlib,json,re,shutil,struct,subprocess,sys,time
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;TOOLS=ROOT/'analysis/emulator-tools';BUILD=HERE/'build/host-native-tests';BUILD.mkdir(parents=True,exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();pins={}
def pin(p):pins[str(p.relative_to(ROOT))]=sha(p)
def expand(p):pin(p);return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1] if (p.parent/m[1]).is_file() else HERE/m[1]),p.read_text(),flags=re.M)
meta_path=HERE/'build/service-host/build.json';meta=json.loads(meta_path.read_text());assert meta['passed'] and meta['originalROMImportsVerified'];pin(meta_path)
for n,h in meta['sourceSHA256'].items():assert sha(ROOT/n)==h;pins[n]=h
arm_path=HERE/'build/host-config-tests/validation.json';arm=json.loads(arm_path.read_text());assert arm['passed'] and arm['groups']==7;pin(arm_path)
for n,h in arm['sourceSHA256'].items():assert sha(ROOT/n)==h;pins[n]=h
fixture=ROOT/'analysis/prototypes/usb-startup'/('service-host-'+str(time.time_ns()));share=fixture/'share';share.mkdir(parents=True)
for item in meta['executables']:
 src=HERE/'build/service-host'/item['file'];assert sha(src)==item['sha256'];shutil.copyfile(src,share/item['file']);pin(src);pin(share/item['file'])
app=ROOT/'usb-sky-menu/GMarket-replacement-v1-candidate';app_build=json.loads((app/'build-validation.json').read_text());assert sha(app/'GMarket.exe')==app_build['sha256'];pin(app/'GMarket.exe');pin(app/'build-validation.json');shutil.copyfile(app/'GMarket.exe',share/'GMarket.exe')
for n,h in app_build['sourceFilesSHA256'].items():assert sha(ROOT/'usb-sky-menu/source-replacement'/n)==h;pins[str(Path('usb-sky-menu/source-replacement')/n)]=h
prior=json.loads((HERE/'build/service-receiver-native-tests/native-validation.json').read_text());assert prior['passed'] and prior['storeExpectedBytesMatched'];old=Path(prior['run'])/'share'
for letter in ['a','b']:shutil.copyfile(old/f'enrollment-{letter}.expected',share/f'seed-{letter}.bin');pin(share/f'seed-{letter}.bin')
(share/'private-identity').mkdir();(share/'empty-private').mkdir()
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
available={e.name for e in pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll')).DIRECTORY_ENTRY_EXPORT.symbols if e.name}
template=ROOT/'usb-sky-menu/source-local/base/build-exe.py';pin(template)
def make(source,name,subdir):
 folder=fixture/subdir;folder.mkdir();(folder/'collector.c').write_text(expand(source));builder=template.read_text();builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M);builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M);builder=builder.replace("exe=OUT/'AzeraCollector.exe'",f'exe=OUT/{name!r}').replace('.data : { *(.data*) }','.data : { LONG(0); *(.data*) }').replace("vs=max(vs,bss['sh_addr']+bss['sh_size']-sec['sh_addr'])","vs=max(vs,bss['sh_addr']+bss['sh_size']-sec['sh_addr']) if bss else vs").replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
 (folder/'build.py').write_text(builder);r=subprocess.run([sys.executable,str(folder/'build.py')],capture_output=True);assert r.returncode==0,r.stderr.decode(errors='replace')[-5000:];pe=pefile.PE(str(share/name));assert all(i.name in available for d in pe.DIRECTORY_ENTRY_IMPORT for i in d.imports);pin(share/name)
make(HERE/'tests/ce-host-native.c','AzeraUsbStartupProbe.exe','probe');make(HERE/'tests/ce-service-child.c','CeServiceBackendProbe.exe','child')
for p in [Path(__file__),TOOLS/'test_azera_boot.py',ROOT/'analysis/firmware/original-os.nb0']:pin(p)
sys.path.insert(0,str(TOOLS));import test_azera_boot as boot
sys.path.insert(0,str(ROOT/'usb-sky-menu/source-replacement'));import native_host
host=native_host.prepare(boot,'service-host-native-host');pin(Path(native_host.__file__))
result=boot.run(tag='service-host',guest_additions=True,application=False,seconds=180,usb_startup_test_root=share,usb_startup_positive_control=True,capture_frames=True,private_completion_marker=(share/'host-test-result.txt','service host startup probe complete'))
raw=(share/'host-test-info.bin').read_bytes();values=list(struct.unpack('<32I',raw));child_path=share/'service-child-info.bin';child=list(struct.unpack('<16I',child_path.read_bytes())) if child_path.is_file() else []
log=TOOLS/'azera-service-host-boot.log';lines=log.read_text(errors='replace').splitlines();start=next((i for i,s in enumerate(lines) if 'Azera legacy autorun queued entry=0' in s),None);exceptions=[s for s in lines[start:] if "Exception '" in s] if start is not None else ['Missing dispatch']
stable=all(sha(ROOT/n)==h for n,h in pins.items());store_ok=all((share/'private-identity'/f'carplay-{x}.db').is_file() and (share/'private-identity'/f'carplay-{x}.db').read_bytes()==(share/f'seed-{x}.bin').read_bytes() for x in ['a','b'])
passed=values[:2]==[0x48535a41,1] and values[2:16]==[1]*14 and values[16] and values[17] and values[16]!=values[17] and values[18] and values[19]==7 and not any(values[20:]) and child[:2]==[0x43425a41,1] and child[2:10]==[1]*8 and not any(child[10:]) and stable and store_ok and not exceptions and result.get('stoppedOnPrivateCompletion') and not result.get('fatalReported')
report=dict(passed=bool(passed),run=str(fixture),results=values,backendResults=child,sourceSHA256=pins,stableBytesVerified=stable,postDispatchExceptions=exceptions,boot=result,host=host,originalROMImportsVerified=True,existingFixtureStoreUnchanged=store_ok,standaloneExecutableStartupTested=True,defaultDisabledTested=True,duplicateHostRefusedTested=True,UIRestartRetainsServiceTested=True,missingIdentityNeverProvisionedTested=True,configuredStoreLoadedTested=True,invalidVersionAndCorruptionFailClosedTested=True,cooperativeStopTested=True,configurationRestoredTested=bool(values[14]),USBReceiverInThisRun=False,actualAuthenticationTested=False,physicalPhoneTested=False,scope='Actual host/start/stop executables and standalone UI on original CE ROM. Explicit preseeded fixture identity/trust and synthetic separate-process backend, no real phone/USB or installed startup.')
shutil.copyfile(log,fixture/'boot.log');(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(BUILD/'native-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['sourceSHA256','boot','host']},indent=2));assert passed

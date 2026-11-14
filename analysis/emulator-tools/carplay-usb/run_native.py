"""Cold-boot original CE against isolated MUSB endpoint0 and a synthetic peer."""
from pathlib import Path
import hashlib,json,os,re,shutil,struct,subprocess,sys,time
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[2];TOOLS=HERE.parent;HOST=TOOLS/'carplay-host'
assert sys.argv[1:] in [[],['--expose-reset'],['--bulk'],['--bulk-exact'],['--bulk-short-fix'],['--ncm'],['--ncm-ip'],['--ncm-ip6'],['--iap'],['--csm'],['--receiver'],['--receiver-provider-fail'],['--receiver-network-fail']];receiver_mode=sys.argv[1:] in [['--receiver'],['--receiver-provider-fail'],['--receiver-network-fail']];receiver_variant=1 if sys.argv[1:]==['--receiver-provider-fail'] else 2 if sys.argv[1:]==['--receiver-network-fail'] else 0;csm_mode=receiver_mode or sys.argv[1:]==['--csm'];iap_mode=csm_mode or sys.argv[1:]==['--iap'];expose_reset=sys.argv[1:]==['--expose-reset'];exact_mode=sys.argv[1:]==['--bulk-exact'];ip6_mode=sys.argv[1:]==['--ncm-ip6'];net_mode=sys.argv[1:]==['--ncm-ip'];ncm_mode=ip6_mode or net_mode or sys.argv[1:]==['--ncm'];short_fix=iap_mode or ncm_mode or sys.argv[1:]==['--bulk-short-fix'];bulk_mode=short_fix or exact_mode or sys.argv[1:]==['--bulk']
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
build=json.loads((HOST/'build-validation.json').read_text());assert build['passed'] and sha(HOST/'cerf.exe')==build['privateHostSHA256']
assert all(sha(TOOLS/path)==value for path,value in build['inputSHA256'].items())
files=[Path(__file__),HERE/'attach_probe.c',HERE/'enum_probe.c',HERE/'musb_ep0.h',HERE/'musb_host.cpp',HERE/'descriptors.h',ROOT/'carplay-ce/ce-config.h',ROOT/'carplay-ce/ce-config.c',ROOT/'carplay-ce/ce-io.h',ROOT/'carplay-ce/ce-io.c',ROOT/'carplay-ce/ce-cache.h',ROOT/'carplay-ce/ce-cache.c',TOOLS/'test_azera_boot.py',HOST/'build-validation.json',HOST/'cerf.exe']
pins={str(p.relative_to(ROOT)):sha(p) for p in files}
for name in ['ntb.c','ntb.h','ncm.c','ncm.h','ce-ncm.c','ce-ncm.h','ncm-discovery.c','ncm-discovery.h','ce-ncm-discovery.c','ce-ncm-discovery.h','ncm-link.c','ncm-link.h','ce-ncm-mac.c','ce-ncm-mac.h']:pins[str((ROOT/'carplay-ce'/name).relative_to(ROOT))]=sha(ROOT/'carplay-ce'/name)
private_rom=None
tag='carplay-hcd-'+str(time.time_ns());fixture=ROOT/'analysis/prototypes/usb-startup'/tag;share=fixture/'share';share.mkdir(parents=True)
if short_fix:
 fix=ROOT/'carplay-ce/build/hcd-short-fix';proof=json.loads((fix/'validation.json').read_text());manifest=json.loads((fix/'build.json').read_text())
 assert proof['passed'] and proof['RXDMAMode0PerPacket'] and manifest['originalUntouched']
 for path,value in proof['sourceSHA256'].items():assert sha(ROOT/path)==value,path
 for p in [fix/'validation.json',fix/'build.json',ROOT/'carplay-ce/build-hcd-short-fix.py',ROOT/'carplay-ce/tests/validate_hcd_short_fix.py']:pins[str(p.relative_to(ROOT))]=sha(p)
 private_rom=fixture/'emulator-only-short-fix.nb0';shutil.copyfile(fix/'emulator-only-short-fix.nb0',private_rom)
 assert sha(private_rom)==manifest['privateROM_SHA256'];pins[str(private_rom.relative_to(ROOT))]=sha(private_rom)
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
available={e.name for e in pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll')).DIRECTORY_ENTRY_EXPORT.symbols if e.name}
def make(source,template,output,dll=False,export='USBDeviceAttach'):
 folder=fixture/(output.replace('.dll','') if dll else 'exe');folder.mkdir();(folder/'collector.c').write_text(source)
 code=template;code=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',code,flags=re.M);code=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r});OUT.mkdir(exist_ok=True)',code,flags=re.M)
 code=code.replace("SRC/'plugin.c'","SRC/'collector.c'").replace("exe=OUT/'AzeraCollector.exe'",f'exe=OUT/{output!r}').replace("exe=OUT/'MatMessage.dll'",f'exe=OUT/{output!r}')
 code=code.replace('.data : { *(.data*) }','.data : { LONG(0); *(.data*) }')
 code=code.replace("vs=max(vs,bss['sh_addr']+bss['sh_size']-sec['sh_addr'])","vs=max(vs,bss['sh_addr']+bss['sh_size']-sec['sh_addr']) if bss else vs")
 code=re.sub(r'^assert not .*pe\.get_warnings.*$',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()",code,flags=re.M)
 # Keep each packer's report inside this private run folder.
 code=re.sub(r'^\(SRC\.parent/[^\n]*\)\.write_text.*$',lambda _:"(SRC/'packer-validation.json').write_text(json.dumps(report,indent=2)+'\\n')",code,flags=re.M)
 if (ip6_mode and not dll) or (receiver_mode and dll):code=code.replace("'imports.o','-target'","'imports.o',"+repr(str(ip6_archive))+",'-target'")
 if dll:code=code.replace('MatM_WndProc',export).replace('MatMessage.dll',output)
 (folder/'build.py').write_text(code);r=subprocess.run([sys.executable,str(folder/'build.py')],capture_output=True)
 assert not r.returncode,r.stderr.decode(errors='replace')[-4000:]
 pe=pefile.PE(str(share/output));assert all(i.name in available for d in pe.DIRECTORY_ENTRY_IMPORT for i in d.imports)
 if dll:assert [e.name for e in pe.DIRECTORY_ENTRY_EXPORT.symbols]==[export.encode()]
 pins[str((share/output).relative_to(ROOT))]=sha(share/output)
io=(ROOT/'carplay-ce/ce-io.c').read_text().replace('#include "ce-io.h"',(ROOT/'carplay-ce/ce-io.h').read_text())
cache=(ROOT/'carplay-ce/ce-cache.c').read_text().replace('#include "ce-cache.h"',(ROOT/'carplay-ce/ce-cache.h').read_text())
ntb=(ROOT/'carplay-ce/ntb.c').read_text().replace('#include "ntb.h"',(ROOT/'carplay-ce/ntb.h').read_text())
ncm=(ROOT/'carplay-ce/ncm.c').read_text().replace('#include "ncm.h"',(ROOT/'carplay-ce/ncm.h').read_text().replace('#include "ntb.h"',''))
ce_ncm=(ROOT/'carplay-ce/ce-ncm.c').read_text().replace('#include "ce-ncm.h"',(ROOT/'carplay-ce/ce-ncm.h').read_text().replace('#include "ce-io.h"','').replace('#include "ncm.h"',''))
discovery=(ROOT/'carplay-ce/ncm-discovery.c').read_text().replace('#include "ncm-discovery.h"',(ROOT/'carplay-ce/ncm-discovery.h').read_text())
ce_discovery=(ROOT/'carplay-ce/ce-ncm-discovery.c').read_text().replace('#include "ce-ncm-discovery.h"',(ROOT/'carplay-ce/ce-ncm-discovery.h').read_text().replace('#include "ce-io.h"','').replace('#include "ce-cache.h"','').replace('#include "ncm-discovery.h"',''))
link=(ROOT/'carplay-ce/ncm-link.c').read_text().replace('#include "ncm-link.h"',(ROOT/'carplay-ce/ncm-link.h').read_text())
mac=(ROOT/'carplay-ce/ce-ncm-mac.c').read_text().replace('#include "ce-ncm-mac.h"',(ROOT/'carplay-ce/ce-ncm-mac.h').read_text().replace('#include "ce-io.h"','').replace('#include "ncm-discovery.h"','').replace('#include "ncm-link.h"',''))
def expand(path):
 return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(path.parent/m[1] if (path.parent/m[1]).is_file() else ROOT/'carplay-ce'/m[1]),path.read_text(),flags=re.M)
net_bridge=expand(ROOT/'carplay-ce/ce-net-ncm.c')
csm_code={name:expand(ROOT/'carplay-ce'/name) for name in ['csm.c','csm-control.c','csm-iap.c']}
for p in [ROOT/'carplay-ce'/n for n in ['csm.c','csm.h','csm-control.c','csm-control.h','csm-iap.c','csm-iap.h']]+[HERE/'csm_usb_worker.c']:pins[str(p.relative_to(ROOT))]=sha(p)
iap_link=expand(ROOT/'carplay-ce/iap-link.c');iap_io=expand(ROOT/'carplay-ce/ce-iap.c')
for p in [ROOT/'carplay-ce'/n for n in ['iap-link.c','iap-link.h','ce-iap.c','ce-iap.h']]+[HERE/'iap_usb_worker.c']:pins[str(p.relative_to(ROOT))]=sha(p)
for name in ['ce-net-ncm.c','ce-net-ncm.h','ce-net.h']:
 pins[str((ROOT/'carplay-ce'/name).relative_to(ROOT))]=sha(ROOT/'carplay-ce'/name)
receiver_code=''
if receiver_mode:
 ip6_meta_path=ROOT/'carplay-ce/build/ip6/build.json';ip6_meta=json.loads(ip6_meta_path.read_text());assert ip6_meta['passed'];ip6_archive=Path(ip6_meta['archive']);assert sha(ip6_archive)==ip6_meta['archiveSHA256'];pins.update(ip6_meta['sourceSHA256'])
 mfi_build_path=ROOT/'carplay-ce/build/mfi-tests/reference-build.json';mfi_build=json.loads(mfi_build_path.read_text());assert mfi_build['passed'];pins.update(mfi_build['sourceSHA256']);mfi_exe=ROOT/'carplay-ce/build/mfi-tests/mfi-reference.exe';assert sha(mfi_exe)==mfi_build['executableSHA256']
 for p in [ip6_meta_path,ip6_archive,mfi_build_path,mfi_exe,HERE/'receiver_usb_worker.c']+[ROOT/'carplay-ce'/n for n in ['mfi-client.c','mfi-client.h','mfi-ip6.c','mfi-ip6.h','mfi-control.c','mfi-control.h','receiver-control.c','receiver-control.h','tests/ce-ip6-native.c','tests/linux-mfi-peer.py']]:pins[str(p.relative_to(ROOT))]=sha(p)
 helpers=(ROOT/'carplay-ce/tests/ce-ip6-native.c').read_text().split('static int datagrams(')[0];helpers=re.sub(r'^#include "([^"\n]+)"',lambda m:expand(ROOT/'carplay-ce'/m[1]),helpers,flags=re.M)
 receiver_code=expand(HERE/'receiver_usb_worker.c').replace('/* @NETWORK_HELPERS@ */',helpers)
make(('#define CP_RECEIVER_LAB 1\n' if receiver_mode else '')+(HERE/'attach_probe.c').read_text().replace('#include "receiver_usb_worker.c"',receiver_code).replace('#include "ce-io.c"',io).replace('#include "ce-cache.c"',cache).replace('#include "ntb.c"',ntb).replace('#include "ncm.c"',ncm).replace('#include "ce-ncm.c"',ce_ncm).replace('#include "ncm-discovery.c"',discovery).replace('#include "ce-ncm-discovery.c"',ce_discovery).replace('#include "ncm-link.c"',link).replace('#include "ce-ncm-mac.c"',mac).replace('#include "ce-net-ncm.c"',net_bridge).replace('#include "iap-link.c"',iap_link).replace('#include "ce-iap.c"',iap_io).replace('#include "iap_usb_worker.c"',(HERE/'iap_usb_worker.c').read_text()).replace('#include "csm_usb_worker.c"',(HERE/'csm_usb_worker.c').read_text()).replace('#include "csm.c"',csm_code['csm.c']).replace('#include "csm-control.c"',csm_code['csm-control.c']).replace('#include "csm-iap.c"',csm_code['csm-iap.c']),(ROOT/'usb-sky-menu/source-safe-loader/build-plugin.py').read_text(),'AzeraCpUsbLab.dll',True)
adapter=(ROOT/'carplay-ce/ce-config.c').read_text().replace('#include "ce-config.h"',(ROOT/'carplay-ce/ce-config.h').read_text())
source=(HERE/'enum_probe.c').read_text().replace('#include "ce-config.c"',adapter)
if net_mode:
 for p in [ROOT/'carplay-ce/ce-net.c',ROOT/'carplay-ce/tests/ce-net-probe.c',HERE/'network_probe_support.c',HERE/'network_socket_probe.c']:
  pins[str(p.relative_to(ROOT))]=sha(p)
 make(expand(ROOT/'carplay-ce/ce-net.c'),(ROOT/'usb-sky-menu/source-safe-loader/build-plugin.py').read_text(),'AzeraNcmNet.dll',True,'DriverEntry')
 source=expand(ROOT/'carplay-ce/tests/ce-net-probe.c')
 source=re.sub(r'extern uint32_t Reg(?:CreateKeyExW|SetValueExW|CloseKey)\([^;]+;\n','',source)
 support=expand(HERE/'network_probe_support.c')
 at=source.index('static uint32_t info[32]')
 source=source[:at]+support+'\n'+source[at:]
 source=re.sub(r'static void pump\(void\)\{.*?\n\}\nstatic uint32_t socket_test', 'static void pump(void){Sleep(5); }\nstatic uint32_t socket_test',source,flags=re.S)
 source=re.sub(r'static uint32_t socket_test\(void\*unused\)\{.*?\n\}\nstatic void save',lambda _:(HERE/'network_socket_probe.c').read_text()+'\nstatic void save',source,flags=re.S)
 source=source.replace(' info[2]=setup();',' info[27]=usb_network_begin(s);if(!info[27])goto done;\n info[2]=setup();')
 source=source.replace('if(WaitForSingleObject(mutex,50)==0){s->online=0;ReleaseMutex(mutex);EventModify(event,3);}', 'usb_command(2,6);')
 source=source.replace('if(WaitForSingleObject(mutex,50)==0){s->online=1;ReleaseMutex(mutex);EventModify(event,3);}', 'usb_command(3,8);')
 source=source.replace(' if(nds)CloseHandle(nds);',' usb_network_end(info);\n if(nds)CloseHandle(nds);')
 (share/'AZERA-NDIS-EMULATOR-ONLY.marker').write_text('Private USB to NDIS integration.\n')
 (share/'NCM-IP.marker').write_text('Synthetic ARP/UDP peer reached only through original USB stack.\n')
if ip6_mode:
 ip6_meta_path=ROOT/'carplay-ce/build/ip6/build.json';ip6_meta=json.loads(ip6_meta_path.read_text());assert ip6_meta['passed']
 ip6_archive=Path(ip6_meta['archive']);assert sha(ip6_archive)==ip6_meta['archiveSHA256'];pins.update(ip6_meta['sourceSHA256'])
 for p in [ip6_archive,ip6_meta_path,ROOT/'carplay-ce/tests/ce-ip6-native.c',ROOT/'carplay-ce/tests/linux-ipv6-peer.py',HERE/'ip6_probe_support.c',HERE/'network_probe_support.c',ROOT/'carplay-ce/ce-ip6-net.c',ROOT/'carplay-ce/ce-ip6-net.h']:
  pins[str(p.relative_to(ROOT))]=sha(p)
 source=expand(ROOT/'carplay-ce/tests/ce-ip6-native.c')
 at=source.index('static int pump(void)')
 support=expand(HERE/'network_probe_support.c').replace('!usb_command(1,7)','!usb_command(1,9)')
 helper=expand(HERE/'ip6_probe_support.c')
 source=source[:at]+support+'\n'+helper+'\n'+source[at:]
 source=re.sub(r'static int pump\(void\)\{.*?\n\}\nstatic int preferred', 'static int pump(void){return usb_ipv6_pump();}\nstatic int preferred',source,flags=re.S)
 source=source.replace('info[2]=cp_ip6_start(mac,GetTickCount(),random_number)==0;', 'info[2]=usb_ipv6_begin(random_number);')
 source=source.replace('cp_ip6_stop();info[14]=1;info[15]=cp_ip6_start(mac,GetTickCount(),random_number)==0;', 'info[15]=usb_ipv6_cycle();info[14]=usb_stats[4];')
 source=source.replace('done:cp_ip6_stop();info[23]=1;', 'done:usb_ipv6_end();info[23]=1;')
 source=source.replace('native receiver IPv6 complete','native receiver IPv6 complete - Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI)')
 (share/'AZERA-IP6-EMULATOR-ONLY.marker').write_text('IPv6/TCP over original USBD and candidate HCD.\n')
 (share/'NCM-IP.marker').write_text('NCM Ethernet frames to isolated Linux IPv6 TAP.\n')
make(source,(ROOT/'usb-sky-menu/source-local/base/build-exe.py').read_text(),'AzeraUsbStartupProbe.exe')
(share/'AZERA-HCD-EMULATOR-ONLY.marker').write_text('Original HCD, synthetic Apple USB descriptors; no physical phone or car.\n')
if iap_mode:
 peer_build=ROOT/('carplay-ce/build/csm-usb-peer/build.json' if csm_mode else 'carplay-ce/build/iap-tests/peer-build.json');peer=json.loads(peer_build.read_text());assert peer['passed'];pins.update(peer['sourceSHA256'])
 peer_exe=ROOT/('carplay-ce/build/csm-usb-peer/csm-usb-peer.exe' if csm_mode else 'carplay-ce/build/iap-tests/iap-peer.exe');assert sha(peer_exe)==peer['executableSHA256']
 for p in [peer_build,peer_exe]:pins[str(p.relative_to(ROOT))]=sha(p)
 assert all(sha(ROOT/name)==value for name,value in pins.items())
 (share/'IAP-LINK.marker').write_text('iAP2 link through actual CE USB IO, with pinned reference protocol peer.\n')
if csm_mode:(share/'CSM-LINK.marker').write_text('Explicit synthetic control/provider interoperability over USB; no real credentials.\n')
if receiver_mode:
 (share/'RECEIVER-LINK.marker').write_text('Combined native USB/control and remote TCP provider fixture.\n')
 if receiver_variant==1:
  (share/'RECEIVER-PROVIDER-FAIL.marker').touch();(share/'MFI-FAIL-CERT.marker').touch()
 if receiver_variant==2:(share/'RECEIVER-NETWORK-FAIL.marker').touch()
if expose_reset:(share/'EXPOSE-RESET.marker').write_text('Exercise actual vendor exposure and original HCD re-enumeration.\n')
if bulk_mode:(share/'BULK-LOOPBACK.marker').write_text('Explicit synthetic USB packet loopback; no CarPlay protocol.\n')
if exact_mode:(share/'BULK-EXACT.marker').write_text('Known-length bulk requests. This does not prove arbitrary short-packet reads.\n')
if ncm_mode:(share/'NCM-LOOPBACK.marker').write_text('Synthetic NCM control/data function, NTB16 packet loopback; no IP or phone session.\n')
sys.path.insert(0,str(TOOLS));import test_azera_boot as boot
boot.HOST=HOST;boot.DEVICE=HOST/'devices/azera-test'
sys.path.insert(0,str(ROOT/'usb-sky-menu/source-replacement'));import native_host
arguments=sys.argv[:];sys.argv=sys.argv[:1]
try:host=native_host.prepare(boot,'carplay-hcd-native-host')
finally:sys.argv=arguments
assert 'AZERA_CP_USB_CONTROL' not in os.environ
os.environ['AZERA_CP_USB_CONTROL']=str(share/'usb-control.bin')
linux_peer=None;linux=None;peer_log=None;iap_peer=None;iap_peer_result=None;iap_log=None;mfi_peer=None;mfi_result=None;mfi_log=None
try:
 if iap_mode:
  iap_log=(fixture/'iap-peer.log').open('wb');iap_peer=subprocess.Popen([str(peer_exe),str(share)],stdout=iap_log,stderr=iap_log)
  deadline=time.monotonic()+10
  while not (share/'iap-peer-ready.json').exists():
   if iap_peer.poll() is not None or time.monotonic()>deadline:raise RuntimeError('iAP2 reference peer did not start')
   time.sleep(.02)
 if receiver_mode:
  mfi_log=(fixture/'mfi-peer.log').open('wb');mfi_peer=subprocess.Popen([str(mfi_exe),str(share)],stdout=mfi_log,stderr=mfi_log)
  deadline=time.monotonic()+10
  while not (share/'mfi-peer-ready.json').exists():
   if mfi_peer.poll() is not None or time.monotonic()>deadline:raise RuntimeError('MFi reference peer did not start')
   time.sleep(.02)
 if ip6_mode or receiver_mode:
  linux_script='linux-mfi-peer.py' if receiver_mode else 'linux-ipv6-peer.py';shutil.copyfile(ROOT/'carplay-ce/tests'/linux_script,fixture/linux_script)
  def wsl(path):
   value=path.resolve().as_posix();return '/mnt/'+value[0].lower()+value[2:]
  peer_log=(fixture/'linux-launch.log').open('wb');linux_peer=subprocess.Popen(['wsl','-d','VPhoneLab','--','unshare','-n','python3',wsl(fixture/linux_script),wsl(share)],stdout=peer_log,stderr=peer_log)
  deadline=time.monotonic()+15
  while not (share/('linux-mfi-ready.json' if receiver_mode else 'linux-ipv6-ready.json')).exists():
   if linux_peer.poll() is not None or time.monotonic()>deadline:raise RuntimeError('Linux peer did not start: '+str(fixture/'linux-launch.log'))
   time.sleep(.05)
 result=boot.run(tag=tag,guest_additions=True,application=False,seconds=140,usb_startup_test_root=share,usb_startup_positive_control=True,private_completion_marker=(share/('ip6-result.txt' if ip6_mode else 'net-result.txt' if net_mode else 'enum-result.txt'),'native receiver IPv6 complete' if ip6_mode else 'native NDIS probe complete' if net_mode else 'native HCD probe complete'),private_rom_image=private_rom)
finally:
 os.environ.pop('AZERA_CP_USB_CONTROL',None)
 if iap_peer is not None:
  (share/'iap-peer-stop').touch()
  try:iap_peer.wait(timeout=5)
  except subprocess.TimeoutExpired:iap_peer.terminate();iap_peer.wait(timeout=5)
  if (share/'iap-peer-result.json').is_file():iap_peer_result=json.loads((share/'iap-peer-result.json').read_text())
 if iap_log is not None:iap_log.close()
 if linux_peer is not None:
  (share/('linux-mfi-stop' if receiver_mode else 'linux-ipv6-stop')).touch()
  try:linux_peer.wait(timeout=10)
  except subprocess.TimeoutExpired:linux_peer.terminate();linux_peer.wait(timeout=5)
  linux_result=share/('linux-mfi-result.json' if receiver_mode else 'linux-ipv6-result.json')
  if linux_result.is_file():linux=json.loads(linux_result.read_text())
 if peer_log is not None:peer_log.close()
 if mfi_peer is not None:
  (share/'mfi-peer-stop').touch()
  try:mfi_peer.wait(timeout=5)
  except subprocess.TimeoutExpired:mfi_peer.terminate();mfi_peer.wait(timeout=5)
  if (share/'mfi-peer-result.json').is_file():mfi_result=json.loads((share/'mfi-peer-result.json').read_text())
 if mfi_log is not None:mfi_log.close()
raw=(share/'enum-info.bin').read_bytes() if (share/'enum-info.bin').exists() else b'';values=struct.unpack('<24I',raw) if len(raw)==96 else (0,)*24
raw=(share/'attach-info.bin').read_bytes() if (share/'attach-info.bin').exists() else b'';attached=struct.unpack('<32I',raw) if len(raw)==128 else (0,)*32
log=TOOLS/f'azera-{tag}-boot.log';text=log.read_text(errors='replace');evidence=[s for s in text.splitlines() if 'CP_USB_LAB' in s]
connected=text.find('CP_USB_LAB synthetic USB connected')
exceptions=[s for s in text.splitlines() if "Exception '" in s and any(n in s for n in ['AzeraUsbStartupProbe','AzeraCpUsbLab'])]
post_connect_exceptions=[s for s in text[connected:].splitlines() if "Exception '" in s] if connected>=0 else []
other_paths={'normal':'cerf-source/build/Release/Win32/cerf.exe','microphone':'microphone-host/cerf.exe','radio':'radio-host/cerf.exe','brightness':'brightness-host/cerf.exe','vehicle':'vehicle-host/cerf.exe'}
others_stable=all(sha(TOOLS/other_paths[name])==value for name,value in build['otherHostSHA256'].items())
original_rom_sha='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
expected_rom_sha=manifest['privateROM_SHA256'] if short_fix else original_rom_sha
rom_verified=result['romSha256']==expected_rom_sha and result['originalROMSha256']==original_rom_sha and sha(ROOT/'analysis/firmware/original-os.nb0')==original_rom_sha
stable=all(sha(ROOT/name)==value for name,value in pins.items());passed=all(values[n]==1 for n in range(2,10)) and values[14]==1 and (not bulk_mode or values[15]==1) and values[:2]==(0x45555a41,1) and result['stoppedOnPrivateCompletion'] and not result['fatalReported'] and not exceptions and not post_connect_exceptions and stable and others_stable and rom_verified
report=dict(ncmIPv6Requested=ip6_mode,ncmIPRequested=net_mode,passed=passed,run=str(fixture),results=list(values),attachResults=list(attached),boot=result,host=host,sourceSHA256=pins,stableBytesVerified=stable,privateExceptions=exceptions,modelTrace=evidence,
 originalHCDDriverUsed=not short_fix,shortFixCandidateHCDUsed=short_fix,ncmRequested=ncm_mode,ROMBytesVerified=rom_verified,expectedROMSHA256=expected_rom_sha,syntheticUSBDevice=True,exposeAndResetRequested=expose_reset,bulkLoopbackRequested=bulk_mode,exactLengthBulkRequests=exact_mode,normalHostsUnchanged=others_stable,postConnectExceptions=post_connect_exceptions,nativeCarPlaySessionEstablished=False,
 scope=('Candidate CE HCD with two receive instruction fixes' if short_fix else 'Original CE HCD')+' and original USBD over isolated register-level MUSB with a synthetic USB peer. NCM mode exercises class negotiation and NTB16 Ethernet-frame loopback only. Exact requests, when selected, do not verify arbitrary short reads. No actual iPhone, native CarPlay session, media, NCM IP interface or real car writes.')
if bulk_mode:
 raw=(share/'bulk-info.bin').read_bytes() if (share/'bulk-info.bin').exists() else b'';report['bulkResults']=list(struct.unpack('<24I',raw)) if len(raw)==96 else []
if ncm_mode:
 raw=(share/'ncm-info.bin').read_bytes() if (share/'ncm-info.bin').exists() else b'';report['ncmResults']=list(struct.unpack('<16I',raw)) if len(raw)==64 else []
 raw=(share/'discovery-info.bin').read_bytes() if (share/'discovery-info.bin').exists() else b'';report['discoveryResults']=list(struct.unpack('<16I',raw)) if len(raw)==64 else []
 raw=(share/'link-info.bin').read_bytes() if (share/'link-info.bin').exists() else b'';report['linkResults']=list(struct.unpack('<32I',raw)) if len(raw)==128 else []
if net_mode:
 raw=(share/'net-info.bin').read_bytes() if (share/'net-info.bin').is_file() else b''
 net=list(struct.unpack('<32I',raw)) if len(raw)==128 else [0]*32
 raw=(share/'ncm-ip-done.bin').read_bytes() if (share/'ncm-ip-done.bin').is_file() else b''
 transport=list(struct.unpack('<16I',raw)) if len(raw)==64 else [0]*16
 report['netResults']=net;report['networkTransportResults']=transport
 report['passed']=net[:2]==[0x4e4e5a41,1] and all(net[i]==1 for i in [2,4,6,9,14,15,16,18,23,24,25,26,27,28,29,30,31]) and net[20]>=3 and not transport[2] and not transport[3] and stable and others_stable and rom_verified and result['stoppedOnPrivateCompletion'] and not result['fatalReported'] and not post_connect_exceptions
 report['scope']='Real CE TCP/IP and NDIS adapter over production NCM bridge, original USBD and candidate receive-fixed HCD, with a synthetic register-level USB ARP/UDP peer. No actual phone, iAP2, authentication or CarPlay session.'
 passed=report['passed']
if ip6_mode:
 def values_file(name,count):
  p=share/name;raw=p.read_bytes() if p.is_file() else b'';return list(struct.unpack('<'+'I'*count,raw)) if len(raw)==count*4 else [0]*count
 v=values_file('ip6-info.bin',32);usb=values_file('ip6-usb-info.bin',32);transport=values_file('ncm-ip-done.bin',16)
 peer_ok=linux is not None and linux['error'] is None and linux['udpEchoes']==6 and linux['tcpConnections']==linux['tcpClosed']==2 and linux['tcpReceived']==linux['tcpEchoed']==27777 and [i['ifname'] for i in linux['interfacesAfterStop']]==['lo']
 passed=v[:2]==[0x36505a41,1] and all(v[i]==1 for i in [2,3,4,5,7,8,9,12,13,14,15,16,18,21,22,23]) and v[6]==v[17]==3 and v[10]==v[11]==20000 and v[19]==v[20]==7777 and not v[26] and usb[:2]==[0x36555a41,1] and all(usb[i]==1 for i in [2,3,4,5,10,11,28,29,30,31]) and usb[6]==2 and not usb[9] and peer_ok and stable and others_stable and rom_verified and result['stoppedOnPrivateCompletion'] and not result['fatalReported'] and not post_connect_exceptions
 report.update(passed=passed,ipv6Results=v,ipv6USBResults=usb,networkTransportResults=transport,linuxPeer=linux,scope='Production CE IPv6/TCP/UDP backend over NCM mailbox, original USBD and candidate receive-fixed HCD into isolated MUSB controller and real Linux IPv6/TCP TAP peer. No physical phone, iAP2, authentication or CarPlay session.')
if iap_mode and not csm_mode:
 raw=(share/'iap-usb-info.bin').read_bytes() if (share/'iap-usb-info.bin').is_file() else b'';v=list(struct.unpack('<32I',raw)) if len(raw)==128 else [0]*32
 peer_ok=iap_peer_result is not None and iap_peer_result['state']==3 and iap_peer_result['deliberatelyDroppedData']==1 and iap_peer_result['deliberatelyDroppedAck']==1 and iap_peer_result['echoedSessions']==10
 passed=passed and v[:2]==[0x32555a41,1] and all(v[i]==1 for i in [2,3,4,10,11,12,22]) and v[5]==10 and v[6]==7414 and v[7]>=1 and v[8]==0 and v[9]==168492 and v[13]==v[14]==v[21]==v[24]==v[25]==v[26]==v[31]==0 and v[15]==1 and v[18:21]==[6,3,1] and v[23]>=1 and v[16]>10 and v[17]>10 and peer_ok
 report.update(passed=passed,iAP2USBRequested=True,iAP2USBResults=v,referencePeer=iap_peer_result,bulkLoopbackRequested=False,USBTransportInThisProof=True,controlSessionMessagesImplemented=False,accessoryAuthenticationEstablished=False,physicalPhoneTested=False,scope='Production iAP2 link and CE USB IO over original USBD and candidate receive-fixed HCD through register-level MUSB to unmodified pinned Rust reference engine. Deliberate dropped ACK/data and fragmented receive stream; controlled cleanup. No phone, authentication or native CarPlay session.')
if csm_mode and not receiver_mode:
 raw=(share/'csm-usb-info.bin').read_bytes() if (share/'csm-usb-info.bin').is_file() else b'';v=list(struct.unpack('<32I',raw)) if len(raw)==128 else [0]*32
 peer_ok=iap_peer_result is not None and iap_peer_result['state']==3 and all(iap_peer_result[name]==1 for name in ['deliberatelyDroppedData','deliberatelyDroppedAck','identifications','certificates','responses']) and iap_peer_result['certificateBytes']==6000 and iap_peer_result['otherEchoes']==3 and iap_peer_result['fixtureAuthenticationOnly']
 passed=passed and v[:2]==[0x33555a41,1] and v[2:4]==[0,0] and all(v[i]==1 for i in [4,5,6,7,8,9,10,21,22,23,30,31]) and v[11:18]==[2,6,3,6322,4,3,1090] and v[18]>=1 and v[19]>=1 and v[20]==v[24]==v[25]==v[26]==v[27]==0 and v[28]==1 and peer_ok
 report.update(passed=passed,csmUSBRequested=True,csmUSBResults=v,referencePeer=iap_peer_result,bulkLoopbackRequested=False,USBTransportInThisProof=True,controlSessionMessagesImplemented=True,realCredentialsUsed=False,fixtureAuthenticationOnly=True,accessoryAuthenticationEstablished=False,physicalPhoneTested=False,scope='Production CSM/control/reliable-link and CE USB IO over original USBD and candidate HCD through emulated MUSB into unchanged Rust CSM/link engines. Split 6KB certificate fixture, coalesced messages, dropped ACK/data recovery and preserved noncontrol sessions. No actual credential or phone authentication, production unplug owner, or native CarPlay media session.')
if receiver_mode:
 def read_values(name):
  raw=(share/name).read_bytes() if (share/name).is_file() else b'';return list(struct.unpack('<32I',raw)) if len(raw)==128 else [0]*32
 v=read_values('receiver-info.bin');cs=read_values('receiver-csm-info.bin');phone=iap_peer_result
 base_ok=v[:3]==[0x52555a41,1,receiver_variant] and v[3:9]==[1,1,0,0,0,0] and v[10]>0 and all(v[i]==1 for i in [15,16,17,18,19,22,30,31]) and v[20]==v[21]==v[27]==0 and cs[20]==cs[24]==cs[25]==cs[26]==0
 network_ok=linux is not None and linux['error'] is None and [i['ifname'] for i in linux['interfacesAfterStop']]==['lo']
 mfi_ok=mfi_result is not None and mfi_result['fixtureOnly']
 phone_ok=phone is not None and phone['state']==3 and phone['deliberatelyDroppedAck']==1 and phone['fixtureAuthenticationOnly']
 if not receiver_variant:
  base_ok=base_ok and v[9]==0 and v[11:13]==[2,2] and v[23:27]==[1,1,3,1090] and v[28]==0 and cs[11:18]==[2,6,3,6322,4,3,1090] and cs[18]>=1 and cs[19]>=1
  network_ok=network_ok and linux['tcpConnections']==linux['tcpClosed']==linux['requests']==2 and linux['tcpReceived']==132 and linux['tcpSent']==6134
  mfi_ok=mfi_ok and mfi_result['requests']==2 and mfi_result['certificates']==mfi_result['signatures']==1 and mfi_result['failures']==mfi_result['protocolQueries']==0 and mfi_result['requestBytes']==132 and mfi_result['responseBytes']==6134
  phone_ok=phone_ok and phone['identifications']==phone['certificates']==phone['responses']==1 and phone['otherEchoes']==3 and phone['deliberatelyDroppedData']==1
 else:
  base_ok=base_ok and v[9]==4 and v[11:13]==[1,0] and v[24]==v[25]==0
  expected_requests=1 if receiver_variant==1 else 0;expected_read=expected_requests;expected_sent=3*expected_requests
  network_ok=network_ok and linux['tcpConnections']==linux['tcpClosed']==linux['requests']==expected_requests and linux['tcpReceived']==expected_read and linux['tcpSent']==expected_sent
  mfi_ok=mfi_ok and mfi_result['requests']==mfi_result['certificates']==mfi_result['failures']==expected_requests and mfi_result['signatures']==0 and mfi_result['requestBytes']==expected_read and mfi_result['responseBytes']==expected_sent
  phone_ok=phone_ok and phone['certificates']==phone['responses']==phone['otherEchoes']==0
  if receiver_variant==1:base_ok=base_ok and v[13]==5
  else:base_ok=base_ok and v[29]==1
 passed=passed and base_ok and network_ok and mfi_ok and phone_ok
 report.update(passed=passed,combinedReceiverRequested=True,expectedTerminalFailure=receiver_variant,receiverResults=v,receiverCSMResults=cs,referencePeer=phone,providerReference=mfi_result,providerTCPPeer=linux,bulkLoopbackRequested=False,USBAndProviderCombined=True,providerEthernetOverUSB=False,fixtureAuthenticationSucceeded=v[24]==1,realCredentialsUsed=False,accessoryAuthenticationEstablished=False,scope='Single native CE owner combines production USB/iAP2/CSM and asynchronous provider client over an independent IPv6/TCP backend into isolated Linux TCP plus unchanged Rust protocol handlers. Explicit fixture credentials and optional provider/network failure; no valid phone authentication, shared USB NCM/provider path or native CarPlay media session.')
receiver_name={0:'native-receiver-validation.json',1:'native-receiver-provider-fail-validation.json',2:'native-receiver-network-fail-validation.json'}[receiver_variant]
(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(HERE/'build'/(receiver_name if receiver_mode else 'native-csm-validation.json' if csm_mode else 'native-iap-validation.json' if iap_mode else 'native-ncm-ip6-validation.json' if ip6_mode else 'native-ncm-ip-validation.json' if net_mode else 'native-ncm-validation.json' if ncm_mode else 'native-short-fix-validation.json' if short_fix else 'native-bulk-exact-validation.json' if exact_mode else 'native-bulk-validation.json' if bulk_mode else 'native-reset-validation.json' if expose_reset else 'native-validation.json')).write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k not in ['boot','host','sourceSHA256','modelTrace']},indent=2))
if not passed:raise SystemExit(1)

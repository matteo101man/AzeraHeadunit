"""Native routed start messages and actual TCP endpoint across three USB epochs."""
from pathlib import Path
import hashlib,json,os,re,shutil,struct,subprocess,sys,time
HERE=Path(__file__).resolve().parents[1];ROOT=HERE.parent;TOOLS=ROOT/'analysis/emulator-tools';HOST=TOOLS/'carplay-composite-host';BUILD=HERE/'build/channel-owner-tests';BUILD.mkdir(parents=True,exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();pins={}
def pin(p):pins[str(p.relative_to(ROOT))]=sha(p)
def checked(path):
 data=json.loads(path.read_text());assert data.get('passed',data.get('built',False));pin(path)
 for name,digest in data.get('sourceSHA256',{}).items():assert sha(ROOT/name)==digest; pins[name]=digest
 return data
host_meta=json.loads((HOST/'build-validation.json').read_text());assert host_meta['passed'] and sha(HOST/'cerf.exe')==host_meta['privateHostSHA256']
assert all(sha(TOOLS/name)==digest for name,digest in host_meta['inputSHA256'].items())
rom_meta=checked(HERE/'build/hcd-abort-fix/build.json');rom=HERE/'build/hcd-abort-fix/emulator-only-abort-fix.nb0';assert sha(rom)==rom_meta['privateROM_SHA256']
ip6=checked(HERE/'build/ip6/build.json');archive=Path(ip6['archive']);assert sha(archive)==ip6['archiveSHA256'];pin(archive)
crypto=checked(HERE/'build/crypto/build.json');crypto_archive=Path(crypto['archive']);assert sha(crypto_archive)==crypto['archiveSHA256'];pin(crypto_archive)
srp=checked(HERE/'build/srp/build.json');srp_archive=Path(srp['archive']);assert sha(srp_archive)==srp['archiveSHA256'];pin(srp_archive)
checked(HERE/'build/control-channel-ip6-tests/validation.json');checked(HERE/'build/control-channel-tests/validation.json')
iap=checked(HERE/'build/session-owner-peer/build.json');iap_exe=HERE/'build/session-owner-peer/session-owner-peer.exe';assert sha(iap_exe)==iap['executableSHA256'];pin(iap_exe)
mfi=checked(HERE/'build/mfi-tests/reference-build.json');mfi_exe=HERE/'build/mfi-tests/mfi-reference.exe';assert sha(mfi_exe)==mfi['executableSHA256'];pin(mfi_exe)
fixture=ROOT/'analysis/prototypes/usb-startup'/('channel-owner-'+str(time.time_ns()));share=fixture/'share';share.mkdir(parents=True)
rtsp_meta=checked(HERE/'build/rtsp-tests/validation.json');oracle=HERE/'build/rtsp-tests/oracle.exe';assert sha(oracle)==rtsp_meta['oracleSHA256'];pin(oracle)
plist_meta=checked(HERE/'build/bplist-tests/validation.json');plist_oracle=HERE/'build/bplist-tests/oracle.exe';assert sha(plist_oracle)==plist_meta['oracleSHA256'];pin(plist_oracle)
sys.path.insert(0,str(HERE/'tests'));import channel_native_vectors as vectors
pin(Path(vectors.__file__));vector_meta=vectors.create(share,oracle,plist_oracle)
assert vector_meta==dict(requestBytes=534,responseBytes=984,statuses=[200,470,200,200,200,500,200],infoBodyBytes=281,requestsEach=7,encryptedRequestsEach=3);pin(share/'info-expected-body.bin')
for path in sorted(share.glob('channel-*.bin')):pin(path)
def expand(p):
 pin(p);return re.sub(r'^#include "([^"\n]+)"',lambda m:expand(p.parent/m[1] if (p.parent/m[1]).is_file() else HERE/m[1]),p.read_text(),flags=re.M)
helpers_path=HERE/'tests/ce-ip6-native.c';pin(helpers_path);helpers=helpers_path.read_text().split('static int datagrams(')[0];helpers=re.sub(r'^#include "([^"\n]+)"',lambda m:expand(HERE/m[1]),helpers,flags=re.M)
helpers,count=re.subn(r'static int pump\(void\)\{.*?\n\}\n(?=static int preferred)', 'static int pump(void);\n',helpers,flags=re.S);assert count==1
assert 'v6-tx-' not in helpers and 'v6-rx-' not in helpers
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));import pefile
available={e.name for e in pefile.PE(str(ROOT/'analysis/firmware/os-extracted/fs/Windows/coredll.dll')).DIRECTORY_ENTRY_EXPORT.symbols if e.name}
def make(source,template,output,dll=False):
 pin(template);folder=fixture/('dll' if dll else 'exe');folder.mkdir();(folder/'collector.c').write_text(source)
 code=template.read_text();code=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',code,flags=re.M);code=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r});OUT.mkdir(exist_ok=True)',code,flags=re.M)
 code=code.replace("SRC/'plugin.c'","SRC/'collector.c'").replace("exe=OUT/'AzeraCollector.exe'",f'exe=OUT/{output!r}').replace("exe=OUT/'MatMessage.dll'",f'exe=OUT/{output!r}')
 code=code.replace('.data : { *(.data*) }','.data : { LONG(0); *(.data*) }').replace("vs=max(vs,bss['sh_addr']+bss['sh_size']-sec['sh_addr'])","vs=max(vs,bss['sh_addr']+bss['sh_size']-sec['sh_addr']) if bss else vs")
 code=re.sub(r'^assert not .*pe\.get_warnings.*$',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()",code,flags=re.M)
 code=re.sub(r'^\(SRC\.parent/[^\n]*\)\.write_text.*$',lambda _:"(SRC/'packer-validation.json').write_text(json.dumps(report,indent=2)+'\\n')",code,flags=re.M)
 if dll:
  assert "'imports.o','-target'" in code;code=code.replace("'imports.o','-target'","'imports.o',"+repr(str(archive))+","+repr(str(srp_archive))+","+repr(str(crypto_archive))+",'-target'");code=code.replace('MatM_WndProc','USBDeviceAttach').replace('MatMessage.dll',output)
 (folder/'build.py').write_text(code);r=subprocess.run([sys.executable,str(folder/'build.py')],capture_output=True);assert r.returncode==0,r.stderr.decode(errors='replace')[-6000:]
 pe=pefile.PE(str(share/output));assert all(i.name in available for d in pe.DIRECTORY_ENTRY_IMPORT for i in d.imports)
 if dll:assert [e.name for e in pe.DIRECTORY_ENTRY_EXPORT.symbols]==[b'USBDeviceAttach']
 pin(share/output)
make(expand(HERE/'tests/ce-channel-owner-client.c').replace('/* @NETWORK_HELPERS@ */',helpers),ROOT/'usb-sky-menu/source-safe-loader/build-plugin.py','AzeraReceiverOwnerLab.dll',True)
make(expand(HERE/'tests/ce-channel-owner-native.c'),ROOT/'usb-sky-menu/source-local/base/build-exe.py','AzeraUsbStartupProbe.exe')
(share/'RECEIVER-OWNER.marker').write_text('Private protocol/provider fixture, production owner lifecycle. No real credentials.\n')
private=fixture/'private.nb0';shutil.copyfile(rom,private)
linux_source=HERE/'tests/linux-channel-peer.py';linux=fixture/'linux-channel-peer.py';shutil.copyfile(linux_source,linux)
router_source=HERE/'tests/channel_owner_peers.py';router=fixture/'channel_owner_peers.py';shutil.copyfile(router_source,router)
def wsl(p):
 s=p.resolve().as_posix();return '/mnt/'+s[0].lower()+s[2:]
settings=fixture/'peers.json';settings.write_text(json.dumps(dict(iap=str(iap_exe),mfi=str(mfi_exe),linuxWSL=wsl(linux),shareWSL=wsl(share),linuxPython='/tmp/azera-channel-venv/bin/python'),indent=2)+'\n')
for p in [Path(__file__),rom,private,linux_source,linux,router_source,router,settings,TOOLS/'test_azera_boot.py',HOST/'cerf.exe',HOST/'build-validation.json',ROOT/'analysis/firmware/original-os.nb0']:pin(p)
sys.path.insert(0,str(TOOLS));import test_azera_boot as boot
boot.HOST=HOST;boot.DEVICE=HOST/'devices/azera-test';sys.path.insert(0,str(ROOT/'usb-sky-menu/source-replacement'));import native_host
host=native_host.prepare(boot,'channel-owner-native-host');pin(Path(native_host.__file__))
assert 'AZERA_CP_USB_CONTROL' not in os.environ;os.environ['AZERA_CP_USB_CONTROL']=str(share/'usb-control.bin');peers=None;result={}
try:
 with (fixture/'peers.log').open('wb') as log:
  peers=subprocess.Popen([sys.executable,str(router),str(share),str(settings)],stdout=log,stderr=log);deadline=time.monotonic()+20
  while not (share/'receiver-peers-ready.json').is_file():
   if peers.poll() is not None or time.monotonic()>deadline:raise RuntimeError('Receiver peers failed: '+str(fixture/'peers.log'))
   time.sleep(.05)
  result=boot.run(tag='channel-owner',guest_additions=True,application=False,seconds=420,usb_startup_test_root=share,usb_startup_positive_control=True,private_rom_image=private,private_completion_marker=(share/'receiver-owner-result.txt','native receiver owner probe complete'))
finally:
 os.environ.pop('AZERA_CP_USB_CONTROL',None)
 if peers is not None:
  (share/'receiver-peers-stop').touch()
  try:peers.wait(timeout=35)
  except subprocess.TimeoutExpired:peers.terminate();peers.wait(timeout=5)
def words(name):
 p=share/name;raw=p.read_bytes() if p.is_file() else b'';return list(struct.unpack('<32I',raw)) if len(raw)==128 else [0]*32
info=words('receiver-owner-info.bin');ready=[words('receiver-ready-'+str(i)+'.bin') for i in range(1,4)];closed=[words('receiver-closed-'+str(i)+'.bin') for i in range(1,4)];final=words('receiver-final.bin');net_records=[words('composite-network-'+str(i)+'.bin') for i in range(1,4)]
peer_path=share/'receiver-peers-result.json';peer_result=json.loads(peer_path.read_text()) if peer_path.exists() else None
log=TOOLS/'azera-channel-owner-boot.log';lines=log.read_text(errors='replace').splitlines();start=next((i for i,s in enumerate(lines) if 'Azera legacy autorun queued entry=0' in s),None);exceptions=[s for s in lines[start:] if "Exception '" in s] if start is not None else ['Missing dispatch boundary']
stable=all(sha(ROOT/name)==digest for name,digest in pins.items());peers_ok=peer_result is not None and peer_result['passed'] and peer_result['processesClosed']
if peers_ok:
 for p in peer_result['sessions']:peers_ok=peers_ok and p['state']==3 and all(p[k]==1 for k in ['deliberatelyDroppedData','deliberatelyDroppedAck','identifications','certificates','responses','sessionStarts']) and p['otherEchoes']==3
 provider=peer_result['provider'];network=peer_result['linux'];peers_ok=peers_ok and provider is not None and provider['requests']==6 and provider['certificates']==provider['signatures']==3 and provider['requestBytes']==396 and provider['responseBytes']==18402 and provider['failures']==0 and provider['fixtureOnly'] and network is not None and network['error'] is None and network['tcpConnections']==network['tcpClosed']==network['requests']==6 and network['tcpReceived']==396 and network['tcpSent']==18402 and [i['ifname'] for i in network['interfacesAfterStop']]==['lo']
 if peers_ok:peers_ok=network['endpointThreadClosed'] and not network['endpointErrors'] and network['endpointClients']==dict(connections=3,closed=3,sent=1602,received=2952,epochs=[1,2,3],requests=21,options=6,unauthorized=3,statuses=[200,470,200,200,200,500,200]*3,receiverInfo=3,pairMessages=6,pairVerified=3,encryptedRequests=9,unavailableMedia=3)
passed=info[:2]==[0x4e575a41,1] and all(info[i]==1 for i in range(2,15)) and final[:7]==[0x46575a41,1,3,1,1,1,1] and peers_ok and stable and not exceptions and result.get('stoppedOnPrivateCompletion') and not result.get('fatalReported') and result.get('romSha256')==rom_meta['privateROM_SHA256']
for epoch,record in enumerate(net_records,1):passed=passed and record[:3]==[0x4e535a41,1,epoch] and record[3]==7 and record[4:10]==[1,1,0x86,5,0x87,3] and all(record[i]>0 for i in [10,11,12,13]) and record[14:26]==[1,1,0,0,2,7,7,1,1,1,1,1] and not any(record[26:])
report=dict(passed=bool(passed),run=str(fixture),results=info,ready=ready,closed=closed,final=final,networkRecords=net_records,peers=peer_result,boot=result,host=host,sourceSHA256=pins,stableBytesVerified=stable,postDispatchExceptions=exceptions,originalROMImportsVerified=True,productionOwnerAndReceiverCombined=True,providerEthernetOverUSB=True,projectionEthernetOverUSB=True,guestDirectEthernetFileIO=False,USBProtocolEpochs=3,fixtureCredentialsOnly=True,accessoryAuthenticationEstablished=False,nativeCarPlaySessionEstablished=False,nativeStartMessageAndAdvertisedEndpointVerified=bool(passed),nativeRTSPRequests=21,receiverInfoResponses=3,nativePairVerifyHandshakes=3,nativeUSBEncryptedControlTested=bool(passed),encryptedRTSPRequests=9,unimplementedMediaAdvertised=False,normalAppIntegrated=False,physicalPhoneTested=False,scope='Three shared CE iAP2/NCM USB epochs with real RTSP pair-verify, full plaintext M4 commit, then encrypted info/SETUP/OPTIONS. Independent Linux crypto and unchanged Rust wire/plist bytes verify actual socket traffic. Fixture credentials/entropy/authorized pairing lookup only; no enrollment, actual MFi credentials, media or physical phone.')
shutil.copyfile(log,fixture/'boot.log');(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(BUILD/'native-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['boot','host','sourceSHA256','peers','ready','closed']},indent=2));assert passed

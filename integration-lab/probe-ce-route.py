"""Original CE service, resolver and off-subnet socket with isolated Linux PPP."""
from pathlib import Path
import hashlib,json,re,shutil,struct,subprocess,sys,time
ROOT=Path(__file__).resolve().parents[1];NET=ROOT/'phone-bridge/network';SRC=ROOT/'usb-sky-menu/source-replacement'
fixture=ROOT/'analysis/prototypes/usb-startup/gmarket-route-probe'/str(time.time_ns());share=fixture/'share';share.mkdir(parents=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
files=[NET/p for p in ['native-stream-probe.c','native-route-probe.c','linux-route-peer.py','net_mailbox.h','ppp-fixture.h','socket-probe.h','service-api.h','ce/service.c','stream.c','ce_abi.h','build-stream.py','build-service.py']]+[Path(__file__),NET.parent/'ce/ce_abi.h',NET.parent/'ce/build-ce.py',ROOT/'usb-sky-menu/source-local/base/build-exe.py']
pins={str(p.relative_to(ROOT)):sha(p) for p in files}
base=(NET/'native-stream-probe.c').read_text().replace('#define NET_DIAL_PROBE 0','#define NET_DIAL_PROBE 1').replace('#define NET_EXTERNAL_PEER 0','#define NET_EXTERNAL_PEER 1').replace('void CollectorEntry(void)','void BaseCollectorEntry(void)')
(fixture/'collector.c').write_text(base+'\n'+(NET/'native-route-probe.c').read_text())
for name in ['net_mailbox.h','ppp-fixture.h','socket-probe.h','service-api.h']:shutil.copyfile(NET/name,fixture/name)
shutil.copyfile(NET/'linux-route-peer.py',fixture/'linux-route-peer.py')
for name,path in [('AzeraNetStream.dll',NET/'dist/AzeraNetStream.dll'),('AzeraNetwork.dll',NET/'dist/service/AzeraNetwork.dll')]:shutil.copyfile(path,share/name)
artifacts={p.name:sha(p) for p in share.glob('*.dll')}
builder=(ROOT/'usb-sky-menu/source-local/base/build-exe.py').read_text();builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M);builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'").replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
(fixture/'build.py').write_text(builder);subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
sys.path.insert(0,str(SRC));import native_host
host=native_host.prepare(boot,'route-probe-native-host')
def wsl(path):
 s=path.resolve().as_posix();return '/mnt/'+s[0].lower()+s[2:]
peer=None;linux=None
try:
 with (fixture/'linux-launch.log').open('wb') as log:
  peer=subprocess.Popen(['wsl','-d','VPhoneLab','--','unshare','-n','python3',wsl(fixture/'linux-route-peer.py'),wsl(share)],stdout=log,stderr=log)
  deadline=time.monotonic()+15
  while not (share/'linux-ready.json').exists():
   if peer.poll() is not None or time.monotonic()>deadline:raise RuntimeError('Linux route peer failed to start: '+str(fixture/'linux-launch.log'))
   time.sleep(.05)
  result=boot.run(tag='gmarket-route',guest_additions=True,application=False,seconds=180,usb_startup_test_root=share,usb_startup_positive_control=True,capture_frames=False,private_completion_marker=(share/'result.txt','route probe complete'))
finally:
 if peer is not None:
  (share/'linux-stop').touch()
  try:peer.wait(timeout=12)
  except subprocess.TimeoutExpired:peer.terminate();peer.wait(timeout=5)
  if (share/'linux-result.json').exists():linux=json.loads((share/'linux-result.json').read_text())
report=dict(passed=False,run=str(fixture),boot=result,host=host,linuxPeer=linux,sourceSHA256=pins,artifactSHA256=artifacts,probeSHA256=sha(share/'AzeraUsbStartupProbe.exe'),compiledSourceSHA256=sha(fixture/'collector.c'),physicalCarTested=False,physicalWiFiTested=False,natPacketForwardingVerified=False,usbTransportInThisProof=False)
if (share/'route-info.bin').exists():
 h=struct.unpack('<32I',(share/'route-info.bin').read_bytes());assert h[:2]==(0x54525a41,1)
 names={2:'initialized',3:'requestedOn',4:'connected',6:'profileReadResult',7:'profileOptions',8:'winsockStartupResult',9:'dnsResolved',11:'socketError',12:'socketCreated',13:'sentBytes',14:'socketReady',15:'receivedBytes',16:'exactPayloadAndPeer',17:'drained',18:'socketWorkerJoined',19:'closedState',20:'closedError',21:'profileRemoved'}
 report.update({name:h[i] for i,name in names.items()});report['headunitIPv4']='.'.join(map(str,struct.pack('<I',h[5])));report['resolvedIPv4']='.'.join(map(str,struct.pack('<I',h[10])))
 report['linuxPeerCleanupVerified']=linux is not None and linux['error'] is None and linux['exitCode'] in [0,5,16] and [i['ifname'] for i in linux['interfacesAfterStop']]==['lo'] and not linux['routesAfterStop'] and not any(a['local']=='198.18.0.1' for i in linux['interfacesAfterStop'] for a in i.get('addr_info',[]))
 report['passed']=bool(result.get('stoppedOnPrivateCompletion')) and not result.get('fatalReported') and all(h[i]==1 for i in [2,3,4,9,12,14,16,17,18,21]) and h[6]==h[8]==h[11]==h[20]==0 and h[7]==0x10 and h[5]==0x02004d0a and h[10]==0x010012c6 and h[13]==h[15]==18 and h[19]==7 and report['linuxPeerCleanupVerified'] and linux['echoed']>=1 and any(q['name']=='headunit.azera.test' and q['type']==1 and q['qclass']==1 for q in linux['dnsQueries'])
for path,value in pins.items():assert sha(ROOT/path)==value,'Input changed during proof: '+path
(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(ROOT/'integration-lab/network-route-native-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['boot','host','sourceSHA256']},indent=2))
if not report['passed']:raise SystemExit(1)

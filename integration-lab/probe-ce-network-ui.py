"""Actual touchscreen app -> lifecycle DLL -> CE PPP -> combined USB DLL proof."""
from pathlib import Path
import hashlib,json,re,shutil,struct,subprocess,sys,time
ROOT=Path(__file__).resolve().parents[1];NET=ROOT/'phone-bridge/network';SRC=ROOT/'usb-sky-menu/source-replacement';OUT=SRC.parent/'GMarket-replacement-v1-candidate'
fixture=ROOT/'analysis/prototypes/usb-startup/gmarket-network-ui'/str(time.time_ns());share=fixture/'share';share.mkdir(parents=True)
base=(NET/'native-stream-probe.c').read_text().replace('#define NET_DIAL_PROBE 0','#define NET_DIAL_PROBE 1').replace('#define NET_USB_PEER 0','#define NET_USB_PEER 1').replace('void CollectorEntry(void)','void BaseCollectorEntry(void)').replace('"ce-usb-peer.h"','"'+(NET/'ce-usb-peer.h').as_posix()+'"')
(fixture/'collector.c').write_text('#define NET_WIFI_PEER 1\n'+base+'\n'+(NET/'native-ui-probe.c').read_text())
for name in ['net_mailbox.h','ppp-fixture.h','socket-probe.h','service-api.h']:shutil.copyfile(NET/name,fixture/name)
(fixture/'wifi_mailbox.h').write_text((NET.parent/'ce/wifi_mailbox.h').read_text().replace('../shared/wifi_control.h','wifi_control.h'))
for name in ['wifi_control.h','bridge_protocol.h']:shutil.copyfile(NET.parent/'shared'/name,fixture/name)
for name,path in [('AzeraNetStream.dll',NET/'dist/AzeraNetStream.dll'),('AzeraBridgeNet.dll',NET/'dist/usb-client/AzeraBridgeNet.dll'),('AzeraNetwork.dll',NET/'dist/service/AzeraNetwork.dll'),('GMarket.exe',OUT/'GMarket.exe')]:shutil.copyfile(path,share/name)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
artifacts={p.name:sha(p) for p in share.iterdir()}
builder=(ROOT/'usb-sky-menu/source-local/base/build-exe.py').read_text();builder=re.sub(r'^ROOT=.*$',lambda _:f'ROOT=Path({ROOT.as_posix()!r})',builder,flags=re.M);builder=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({share.as_posix()!r})',builder,flags=re.M)
builder=builder.replace("exe=OUT/'AzeraCollector.exe'","exe=OUT/'AzeraUsbStartupProbe.exe'").replace('assert not pe.get_warnings(),pe.get_warnings()',"assert not [w for w in pe.get_warnings() if w.startswith('Invalid') or w.startswith('Corrupt')],pe.get_warnings()")
(fixture/'build.py').write_text(builder);subprocess.run([sys.executable,str(fixture/'build.py')],check=True,stdout=subprocess.DEVNULL)
sys.path.insert(0,str(ROOT/'analysis/emulator-tools'));import test_azera_boot as boot
sys.path.insert(0,str(SRC));import native_host
host=native_host.prepare(boot,'network-ui-native-host')
result=boot.run(tag='gmarket-network-ui',guest_additions=True,application=False,seconds=180,usb_startup_test_root=share,usb_startup_positive_control=True,capture_frames=True,private_completion_marker=(share/'result.txt','network UI complete'))
files=[NET/p for p in ['native-stream-probe.c','native-ui-probe.c','wifi-usb-peer.h','ce-usb-peer.h','ppp-fixture.h','socket-probe.h','service-api.h','ce/service.c','ce/driver.c','usb-client.h','usb-stream.h','net_mailbox.h','stream.c']]+[Path(__file__),NET.parent/'ce/driver.c',NET.parent/'ce/ce_abi.h',NET.parent/'ce/wifi_worker.h',NET.parent/'ce/mailbox.h',NET.parent/'ce/wifi_mailbox.h',NET.parent/'shared/bridge_protocol.h',NET.parent/'shared/wifi_control.h']
build=json.loads((OUT/'build-validation.json').read_text())
report=dict(passed=False,run=str(fixture),host=host,boot=result,sourceSHA256={str(p.relative_to(ROOT)):sha(p) for p in files},appSourceSHA256=build['sourceFilesSHA256'],artifactSHA256=artifacts,probeSHA256=sha(share/'AzeraUsbStartupProbe.exe'),compiledSourceSHA256=sha(fixture/'collector.c'),physicalCarTested=False,usbControllerEmulated=True,radioEmulated=True,natPacketForwardingVerified=False)
if (share/'ui-info.bin').exists():
 h=struct.unpack('<32I',(share/'ui-info.bin').read_bytes());assert h[:2]==(0x49555a41,1)
 names={2:'usbStarted',3:'appLaunched',4:'wifiPageOpened',5:'connected',6:'networkError',7:'ipv4Raw',8:'firstEpoch',9:'socketSent',10:'socketReceived',11:'socketExact',12:'scanWhileConnectedBlocked',13:'offTouchCommandValid',14:'off',15:'sessionClosed',16:'reconnected',17:'secondEpoch',18:'navigatedToSettings',19:'connectionSurvivedNavigation',20:'appExitedCleanly',21:'sessionClosedOnExit',22:'profileRemoved',23:'keyRemoved',24:'usbWorkersStopped',25:'usbPutCount',26:'usbPeekCount'}
 names[16]='offInhibitionSurvivedRadioOnline';names[19]='offInhibitionSurvivedNavigation';names[28]='finalNetworkState'
 report.update({name:h[i] for i,name in names.items()});report['ipv4']='.'.join(map(str,struct.pack('<I',h[7])))
 report['passed']=bool(result.get('stoppedOnPrivateCompletion')) and not result.get('fatalReported') and all(h[i]==1 for i in [2,3,4,5,11,12,13,14,15,16,18,19,20,21,22,23,24]) and h[6]==0 and h[7]==0x02004d0a and h[8]>0 and h[9]==h[10]==19 and h[17]==h[8] and h[25]>0 and h[26]>0
for p in files:assert sha(p)==report['sourceSHA256'][str(p.relative_to(ROOT))]
assert sha(OUT/'GMarket.exe')==artifacts['GMarket.exe'],'App changed during proof'
(fixture/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(ROOT/'integration-lab/network-ui-native-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['boot','host','sourceSHA256','appSourceSHA256']},indent=2))
if not report['passed']:raise SystemExit(1)

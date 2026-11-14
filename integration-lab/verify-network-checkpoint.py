"""Check current CE network artifacts against completed native proofs; no reruns."""
from pathlib import Path
import hashlib,json
ROOT=Path(__file__).resolve().parents[1];NET=ROOT/'phone-bridge/network'
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
driver=sha(NET/'dist/AzeraNetStream.dll')
build=json.loads((NET/'dist/ce-build-summary.json').read_text())[0]
assert build['sha256']==driver and build['imports_resolve_in_original_rom']
rom=sha(ROOT/'analysis/firmware/original-os.nb0')
records={}
for name in ['ce-stream-probe.json','ce-ppp-dial-probe.json','ce-ppp-linux-probe.json','ce-ppp-usb-probe.json']:
    record=json.loads((ROOT/'integration-lab'/name).read_text());run=Path(record['run']);share=run/'share'
    assert record['driverSHA256']==driver==sha(share/'AzeraNetStream.dll'),name
    for path,value in record['sourceSHA256'].items():assert sha(ROOT/path)==value,(name,path)
    assert record['probeExecutableSHA256']==sha(share/'AzeraUsbStartupProbe.exe')
    assert record['probeBuilderSHA256']==sha(ROOT/'usb-sky-menu/source-local/base/build-exe.py')
    text=(NET/'native-stream-probe.c').read_text().replace('#define NET_DIAL_PROBE 0',f"#define NET_DIAL_PROBE {int(record['dialRequested'])}").replace('#define NET_EXTERNAL_PEER 0',f"#define NET_EXTERNAL_PEER {int(record['linuxPeerRequested'])}").replace('#define NET_USB_PEER 0',f"#define NET_USB_PEER {int(record['usbPeerRequested'])}")
    if record['usbPeerRequested']:text=text.replace('"ce-usb-peer.h"','"'+(NET/'ce-usb-peer.h').as_posix()+'"')
    assert (run/'collector.c').read_text()==text and record['compiledProbeSHA256']==sha(run/'collector.c')
    assert record['boot']['romSha256']==rom and record['boot']['stoppedOnPrivateCompletion']
    assert not record['boot']['fatalReported'] and not record['boot']['stoppedOnPrivateException']
    assert all(record.get(k) for k in ['probeComplete','streamVerified','serialInteropVerified','rasProviderVerified','rasEntryVerified','deactivated'])
    assert not record['physicalCarTested']
    if record['dialRequested']:
        assert record['pppNegotiated'] and record['ceSocketDataVerified'] and record['pppControlNegotiationVerified']
        assert record['dial']['state']==8192 and record['dial']['result']==record['dial']['error']==0
        assert record['dial']['hangupResult']==record['dial']['joinResult']==0
        assert record['socket']['sentBytes']==record['socket']['receivedBytes']==19
        assert record['socket']['exactPayloadAndPeer'] and record['socket']['error']==0
    if record['linuxPeerRequested']:
        assert record['linuxIPVerified'] and record['linuxPeerCleanupVerified']
        assert record['linuxPeer']['echoed']>=1 and record['linuxPeer']['error'] is None
    if record['usbPeerRequested']:
        assert record['usbTransportOriginalROMVerified'] and record['usbPeer']['workersQuiescent']
        assert record['usbDriverSHA256']==sha(NET/'dist/usb-client/AzeraBridgeNet.dll')==sha(share/'AzeraBridgeNet.dll')
        assert record['usbPeer']['workersStartedMask']==3 and record['usbPeer']['workersStoppedMask']==0
    records[name]=dict(reportSHA256=sha(ROOT/'integration-lab'/name),run=str(run))
for filename,required in [('usb-client-validation.json',11),('ce-usb-validation.json',12)]:
    proof=json.loads((NET/filename).read_text());assert proof['passed']
    for path,value in proof['sourceSHA256'].items():assert sha(ROOT/path)==value,(filename,path)
    if 'hostCases' in proof:assert proof['hostCases']==proof['compiledARMCases']==required
    else:assert len(proof['cases'])==required and proof['driverSHA256']==sha(NET/'dist/usb-client/AzeraBridgeNet.dll')
service=json.loads((ROOT/'integration-lab/network-service-native-validation.json').read_text())
assert service['passed'] and service['ipv4']=='10.77.0.2' and service['socketExact']
assert all(service[k] for k in ['off','sessionClosed','reconnected','drained','privateProfileRemoved','privateKeyRemoved','usbWorkersStopped'])
assert service['closedState']==7 and service['closedError']==0
assert all(service[k] for k in ['deviceWiFiFaultReported','faultSessionClosed','explicitRetryOff','reconnectedAfterFault','socketExactAfterFault'])
assert service['deviceWiFiFaultError']==0x21000004 and service['ipv4AfterFault']=='10.77.0.2'
failure=json.loads((NET/'ce-service-validation.json').read_text())
assert failure['passed'] and failure['compiledARMDLL'] and len(failure['cases'])==13
assert failure['driverSHA256']==sha(NET/'dist/service/AzeraNetwork.dll')
for path,value in failure['sourceSHA256'].items():assert sha(ROOT/path)==value,('ce-service-validation.json',path)
ui=json.loads((ROOT/'integration-lab/network-ui-native-validation.json').read_text())
assert ui['passed'] and ui['ipv4']=='10.77.0.2' and ui['socketExact']
assert all(ui[k] for k in ['scanWhileConnectedBlocked','offTouchCommandValid','offInhibitionSurvivedRadioOnline','offInhibitionSurvivedNavigation','appExitedCleanly','sessionClosedOnExit','profileRemoved','keyRemoved','usbWorkersStopped'])
app=ROOT/'usb-sky-menu/GMarket-replacement-v1-candidate';src=ROOT/'usb-sky-menu/source-replacement'
assert ui['artifactSHA256']['GMarket.exe']==sha(app/'GMarket.exe')
assert ui['appSourceSHA256']==json.loads((app/'build-validation.json').read_text())['sourceFilesSHA256']
for name,value in ui['appSourceSHA256'].items():assert sha(src/name)==value,name
visual=json.loads((ROOT/'integration-lab/network-ui/visual-validation.json').read_text())
assert visual['executableSHA256']==sha(app/'GMarket.exe') and visual['reportSHA256']==sha(ROOT/'integration-lab/network-ui-native-validation.json')
for name,value in visual['images'].items():assert sha(ROOT/'integration-lab/network-ui'/name)==value,name
for filename,proof in [('network-service-native-validation.json',service),('network-ui-native-validation.json',ui)]:
 for path,value in proof['sourceSHA256'].items():assert sha(ROOT/path)==value,(filename,path)
 share=Path(proof['run'])/'share'
 for name,value in proof['artifactSHA256'].items():
  current=app/name if name=='GMarket.exe' else NET/({'AzeraNetwork.dll':'dist/service','AzeraBridgeNet.dll':'dist/usb-client','AzeraNetStream.dll':'dist'}[name])/name
  assert sha(share/name)==sha(current)==value,(filename,name)
 assert proof['boot']['romSha256']==rom and proof['boot']['stoppedOnPrivateCompletion'] and not proof['boot']['fatalReported']
 assert proof['probeSHA256']==sha(share/'AzeraUsbStartupProbe.exe') and proof['compiledSourceSHA256']==sha(Path(proof['run'])/'collector.c')
 records[filename]=dict(reportSHA256=sha(ROOT/'integration-lab'/filename),run=proof['run'])
route=json.loads((ROOT/'integration-lab/network-route-native-validation.json').read_text())
assert route['passed'] and route['dnsResolved'] and route['exactPayloadAndPeer'] and route['linuxPeerCleanupVerified']
assert route['headunitIPv4']=='10.77.0.2' and route['resolvedIPv4']=='198.18.0.1' and route['profileOptions']==0x10
assert route['sentBytes']==route['receivedBytes']==18 and route['socketError']==route['closedError']==0
assert route['socketWorkerJoined'] and route['drained'] and route['profileRemoved']
assert route['linuxPeer']['echoed']>=1 and not route['linuxPeer']['routesAfterStop']
assert any(q['name']=='headunit.azera.test' and q['type']==1 and q['qclass']==1 for q in route['linuxPeer']['dnsQueries'])
assert route['boot']['romSha256']==rom and route['boot']['stoppedOnPrivateCompletion'] and not route['boot']['fatalReported']
for path,value in route['sourceSHA256'].items():assert sha(ROOT/path)==value,('network-route-native-validation.json',path)
run=Path(route['run']);share=run/'share'
assert sha(run/'linux-route-peer.py')==sha(NET/'linux-route-peer.py')
compiled=(NET/'native-stream-probe.c').read_text().replace('#define NET_DIAL_PROBE 0','#define NET_DIAL_PROBE 1').replace('#define NET_EXTERNAL_PEER 0','#define NET_EXTERNAL_PEER 1').replace('void CollectorEntry(void)','void BaseCollectorEntry(void)')+'\n'+(NET/'native-route-probe.c').read_text()
assert (run/'collector.c').read_text()==compiled and sha(run/'collector.c')==route['compiledSourceSHA256']
assert sha(share/'AzeraUsbStartupProbe.exe')==route['probeSHA256']
for name,value in route['artifactSHA256'].items():
 current=NET/('dist/service' if name=='AzeraNetwork.dll' else 'dist')/name
 assert sha(share/name)==sha(current)==value,name
records['network-route-native-validation.json']=dict(reportSHA256=sha(ROOT/'integration-lab/network-route-native-validation.json'),run=str(run))
result=dict(passed=True,producerSHA256=sha(Path(__file__)),driverSHA256=driver,usbDriverSHA256=sha(NET/'dist/usb-client/AzeraBridgeNet.dll'),romSHA256=rom,proofs=records,
    originalCEPPPInterfaceVerified=True,originalCESocketRoundTripVerified=True,independentLinuxPeerVerified=True,
    esp32USBRawTransportImplemented=True,originalCEUSBNetworkTransportVerified=True,usbControllerAndDeviceEmulated=True,
    esp32WiFiRoutingVerified=False,physicalCarTested=False,
    originalCENetworkServiceLifecycleVerified=True,headunitWiFiNetworkUIIntegrated=True,originalCEWiFiUSBNetworkUIVerified=True,
    networkServiceARMFailureFixturesVerified=True,originalCEDeviceWiFiFaultAndRetryVerified=True,
    originalCEDNSResolverVerified=True,originalCEOffSubnetRouteVerified=True,independentLinuxDNSAndOffSubnetPeerVerified=True,
    networkPrototypeIncludedInHeadunitRelease=False,fullFactoryReplacementComplete=False)
(ROOT/'integration-lab/network-checkpoint-validation.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps(result,indent=2))

"""Check the separate ESP32 network build and its controlled execution proofs."""
from pathlib import Path
import hashlib,json,subprocess,sys
ROOT=Path(__file__).resolve().parents[1];NET=ROOT/'phone-bridge/network';DIST=NET/'dist/esp32-network'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def pins(report):
    for path,value in report['sourceSHA256'].items():assert sha(ROOT/path)==value,path
build=json.loads((DIST/'build-validation.json').read_text());assert build['built'] and build['sourceUnchangedDuringBuild']
assert build['producerSHA256']==sha(NET/'build-firmware.py');pins(build)
assert build['configSHA256']==sha(NET/'firmware/sdkconfig.azera_network_s3')
assert build['dependencyLockSHA256']==sha(NET/'firmware/dependencies.lock')
assert build['elfSHA256']==sha(NET/'firmware/.pio/build/azera_network_s3/firmware.elf')
for name,value in build['artifactSHA256'].items():assert sha(DIST/name)==value,name
assert not build['flashed'] and not build['physicalUSBTested'] and not build['physicalWiFiTested']
wire=json.loads((NET/'usb-stream-validation.json').read_text());assert wire['passed'] and wire['hostCases']==wire['compiledARMCases']==7;pins(wire)
service=json.loads((NET/'network-service-validation.json').read_text());assert service['passed'] and len(service['checks'])==15;pins(service)
napt=json.loads((NET/'napt-packet-validation.json').read_text());assert napt['passed'] and napt['hostCompiledActualSDKNAPT'] and len(napt['cases'])==10;pins(napt)
assert sha(Path(napt['library']))==napt['librarySHA256'] and napt['firmwareBuildReportSHA256']==sha(DIST/'build-validation.json')
napt_source='phone-bridge\\.platformio\\packages\\framework-espidf\\components\\lwip\\lwip\\src\\core\\ipv4\\ip4_napt.c'
assert napt['sourceSHA256'][napt_source]==build['sourceSHA256'][napt_source]
assert not napt['completeFirmwarePacketForwardingVerified'] and not napt['xtensaRuntimeEmulated']
subprocess.run([sys.executable,str(ROOT/'integration-lab/verify-network-checkpoint.py')],check=True,stdout=subprocess.DEVNULL)
result=dict(passed=True,producerSHA256=sha(Path(__file__)),firmwareBuildSHA256=sha(DIST/'build-validation.json'),
 usbWireProofSHA256=sha(NET/'usb-stream-validation.json'),serviceProofSHA256=sha(NET/'network-service-validation.json'),
 sdkNAPTPacketProofSHA256=sha(NET/'napt-packet-validation.json'),esp32SDKPacketTranslationHostVerified=True,completeFirmwarePacketForwardingVerified=False,
 staticRAMBytes=build['staticRAMBytes'],flashBytes=build['flashBytes'],appPartitionBytes=build['appPartitionBytes'],
 esp32PPPServerAndNATCompiled=True,usbWireHostAndARMVerified=True,serviceSchedulerFixtureVerified=True,
 ceSocketPathSeparatelyVerified=True,ceDNSAndOffSubnetRouteSeparatelyVerified=True,ceUSBTransportImplemented=True,ceUSBTransportOriginalROMVerified=True,usbControllerAndDeviceEmulated=True,xtensaRuntimeEmulated=False,
 natPacketForwardingVerified=False,physicalUSBTested=False,physicalWiFiTested=False,physicalCarTested=False,
 includedInHeadunitRelease=False,fullFactoryReplacementComplete=False)
(ROOT/'integration-lab/esp32-network-checkpoint-validation.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))

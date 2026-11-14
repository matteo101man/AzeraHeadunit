"""Verify the current artifacts match the stored proof inputs; no tests are rerun."""
from pathlib import Path
import hashlib,json,subprocess,sys
ROOT=Path(__file__).resolve().parents[1]
SRC=ROOT/'usb-sky-menu/source-replacement'
CANDIDATE=SRC.parent/'GMarket-replacement-v1-candidate'
def read(p):return json.loads(p.read_text())
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
build=read(CANDIDATE/'build-validation.json')
app=sha(CANDIDATE/'GMarket.exe')
for name in ('native-validation.json','phone-files-native-validation.json'):
    report=read(CANDIDATE/name)
    assert report['passed'] and report['executableSHA256']==app
    assert report['sourceFilesSHA256']==build['sourceFilesSHA256']
regression=read(CANDIDATE/'native-validation.json')
assert regression['nativePenContactCancellationTested']
assert regression['producerSHA256']==sha(SRC/'run-native.py')
for name,value in build['sourceFilesSHA256'].items():assert sha(SRC/name)==value,name
arm=read(SRC/'build/phone-files-tests/validation.json')
assert arm['passed']
for name,value in arm['source_sha256'].items():assert sha(SRC/name)==value,name
phone=ROOT/'phone-bridge'
receiver=sha(phone/'shared/file_transfer.h')
portable=read(phone/'tests/build-file-transfer/validation.json')
assert portable['passed'] and portable['sharedHeaderSHA256']==receiver
for kind,source in [('swift',phone/'iphone/AzeraFileSender.swift'),('java',phone/'android/src/local/azera/bridge/FileSender.java')]:
    report=read(Path(f'D:/AzeraEmulators/{kind}-tests/interop.json'))
    assert report['passed'] and report['receiverSHA256']==receiver and report['senderSHA256']==sha(source)
swift=read(Path('D:/AzeraEmulators/swift-tests/interop.json'))
assert swift['wireSHA256']==sha(phone/'iphone/AzeraBridgeWire.swift') and swift['wireVectors'].startswith('PASS ')
assert swift['producerSHA256']==sha(phone/'tests/swift_file_interop.py')
for name,value in swift['harnessSHA256'].items():assert sha(phone/'tests'/name)==value,name
android=read(phone/'android/dist/build-validation.json')
apk=sha(phone/'android/dist/AzeraBridgeLab.apk')
assert android['built'] and android['apkSHA256']==apk
assert android['producerSHA256']==sha(phone/'android/build.py')
for name,value in android['sourcesSHA256'].items():assert sha(phone/'android'/name)==value,name
ble=read(Path('D:/AzeraEmulators/android-build/ble-integration.json'))
assert ble['passed'] and ble['apkSHA256']==apk
assert ble['receiverFile']['authenticated'] and ble['receiverFile']['encrypted']
native=read(CANDIDATE/'phone-files-native-validation.json')
assert native['producerSHA256']==sha(SRC/'run-phone-files-native.py')
assert native['probeSHA256']==sha(SRC/'private/phone-files-native.c')
combined=read(ROOT/'integration-lab/combined-validation.json')
assert combined['passed'] and combined['native']['executableSHA256']==app
assert combined['native']['sourceFilesSHA256']==build['sourceFilesSHA256']
assert combined['android']['apkSHA256']==apk and combined['android']['nativeCEBackend']
for name,value in combined['sourceSHA256'].items():assert sha(ROOT/'integration-lab'/name)==value,name
received=Path(combined['ceFile']);assert sha(received)==combined['android']['fixtureSHA256']
redraw=read(SRC/'build/redraw-tests/ui-validation.json');assert redraw['passed']
for name,value in redraw['source_sha256'].items():assert sha(SRC/name)==value,name
pen=read(SRC/'build/pen-tests/ui-validation.json');assert pen['passed']
for name,value in pen['source_sha256'].items():assert sha(SRC/name)==value,name
ios=read(ROOT/'integration-lab/ios-arm-usb-validation.json');assert ios['passed']
assert ios['driverSHA256']==sha(ROOT/'iphone-usb/dist/AzeraIPhone.dll')
for name,value in ios['sourceSHA256'].items():assert sha(ROOT/name)==value,name
tls=read(ROOT/'integration-lab/ios-pc-tls-validation.json');assert tls['passed'] and tls['tls']['ok'] and tls['tls']['failure']==0
assert tls['producerSHA256']==sha(ROOT/'integration-lab/test-ios-pc-tls.py')
assert tls['peerSHA256']==sha(ROOT/'integration-lab/ios-lockdown-stream.py')
assert tls['clientSHA256']==sha(Path(tls['run'])/'pc-tls-client.exe')
for name,value in tls['tlsSourcesSHA256'].items():assert sha(ROOT/name)==value,name
armtls=read(ROOT/'integration-lab/ios-arm-tls-validation.json');assert armtls['passed'] and armtls['trust']=='TLS session open'
assert armtls['driverSHA256']==ios['driverSHA256'] and armtls['pairSHA256']==tls['pairSHA256']
assert armtls['coordinatedGuestClocks'] and armtls['modeRequestWithheld']
for name,value in armtls['sourceSHA256'].items():assert sha(ROOT/name)==value,name
pause=read(ROOT/'integration-lab/ios-usb-pause-validation.json');assert pause['passed']
assert pause['producerSHA256']==sha(ROOT/'integration-lab/test-ios-usb-pause.py')
iphone_app=read(phone/'iphone/build-validation.json')
assert iphone_app['built'] and iphone_app['compiledUIKitCoreBluetooth']
assert iphone_app['ipaSHA256']==sha(Path(iphone_app['ipa']))
for name,value in iphone_app['sourceSHA256'].items():assert sha(phone/'iphone'/name)==value,name
iphone_vm=read(ROOT/'integration-lab/ios-companion-validation.json')
assert iphone_vm['passed'] and iphone_vm['installed'] and iphone_vm['launched'] and iphone_vm['foregroundVerified']
assert iphone_vm['ipaSHA256']==iphone_app['ipaSHA256'] and iphone_vm['sourceSHA256']==iphone_app['sourceSHA256']
assert iphone_vm['producerSHA256']==sha(ROOT/'integration-lab/probe-ios-companion.py')
assert sha(Path(iphone_vm['screenshot'].replace('/mnt/d/','D:/')))==iphone_vm['screenshotSHA256']
iphone_visual=read(ROOT/'integration-lab/ios-companion-visual.json')
assert iphone_visual['renderedUI'] and iphone_visual['ipaSHA256']==iphone_app['ipaSHA256']
assert sha(Path(iphone_visual['screenshot']))==iphone_visual['screenshotSHA256']
assert iphone_visual['coreBluetoothState']=='unsupported' and not iphone_visual['physicalBLETested']
wifi=read(phone/'dist/wifi-lab/build-validation.json');assert wifi['built'] and not wifi['flashed']
for name,value in wifi['sourceSHA256'].items():assert sha(ROOT/name)==value,name
for name,value in wifi['artifactsSHA256'].items():assert sha(phone/'dist/wifi-lab'/name)==value,name
for test in ['build-wifi','build-wifi-service']:
    proof=read(phone/'tests'/test/'validation.json');assert proof['passed']
    for name,value in proof['sourceSHA256'].items():assert sha(ROOT/name)==value,name
wifi_driver=read(phone/'tests/build-wifi-driver/validation.json');assert wifi_driver['passed']
assert wifi_driver['driverSHA256']==sha(phone/'dist/AzeraBridge.dll')
for name,value in wifi_driver['sourceSHA256'].items():assert sha(ROOT/name)==value,name
wifi_ui=read(SRC/'build/wifi-tests/ui-validation.json');assert wifi_ui['passed']
for name,value in wifi_ui['source_sha256'].items():assert sha(SRC/name)==value,name
wifi_native=read(CANDIDATE/'wifi-native-validation.json');assert wifi_native['passed'] and wifi_native['nativeCEWiFiControlsTested']
assert wifi_native['executableSHA256']==app and wifi_native['sourceFilesSHA256']==build['sourceFilesSHA256']
assert wifi_native['producerSHA256']==sha(SRC/'run-wifi-native.py') and wifi_native['probeSHA256']==sha(SRC/'private/wifi-native.c')
wifi_visual=read(ROOT/'integration-lab/wifi-ui/visual-validation.json');assert wifi_visual['executableSHA256']==app
for name,value in wifi_visual['images'].items():assert sha(ROOT/'integration-lab/wifi-ui'/name)==value,name
subprocess.run([sys.executable,str(ROOT/'integration-lab/verify-esp32-network-checkpoint.py')],check=True,stdout=subprocess.DEVNULL)
subprocess.run([sys.executable,str(ROOT/'integration-lab/verify-network-setup.py')],check=True,stdout=subprocess.DEVNULL)
subprocess.run([sys.executable,str(ROOT/'integration-lab/verify-radio-controls.py')],check=True,stdout=subprocess.DEVNULL)
subprocess.run([sys.executable,str(ROOT/'integration-lab/verify-sound-controls.py')],check=True,stdout=subprocess.DEVNULL)
subprocess.run([sys.executable,str(ROOT/'integration-lab/verify-storage-aero.py')],check=True,stdout=subprocess.DEVNULL)
result={'passed':True,'appSHA256':app,'androidAPK_SHA256':apk,
        'proofs':['integrated ARM receiver/UI','original CE inbox and readback','original CE regression',
                  'C receiver host/ARM','Swift sender interop','Java sender + framing interop','Android authenticated virtual BLE transfer',
                  'coupled Android/BLE/original-CE saved file','ARM window redraw cadence and immediate tap/status feedback',
                  'ARM contact/capture/cancel routing','original CE contact cancellation and jitter',
                  'actual ARM iPhone USB driver against live iOS VM USBmux/lockdown QueryType',
                  'production TLS core mutual authentication to live iOS VM',
                  'private QEMU USB pause/resume without unplug or paused DMA',
                  'actual ARM driver mutual TLS to live iOS with coordinated guest clocks',
                  'full SwiftUI/CoreBluetooth app compiled and packaged against Apple SDK',
                  'installed iOS companion verified in VM foreground; rendered UI inspected separately',
                  'optional ESP32 Wi-Fi firmware compiled; production C service and parser host fixture tests',
                  'actual ARM CE USB Wi-Fi driver with completion/USB fixtures',
                  'centered Wi-Fi network/password controls and worker on original CE ROM; synthetic driver mailbox'],
        'physicalCarTested':False,'combinedAndroidToCEPathTested':True,'UIKitAppBuilt':True,
        'UIKitAppInstalledInVM':iphone_app['installedInVM'],'UIKitAppLaunchedInVM':iphone_app['launchedInVM'],
        'iPhoneVMCoreBluetoothState':iphone_visual['coreBluetoothState'],
        'ESP32WiFiFirmwareBuilt':True,'ESP32WiFiCEControlsImplemented':True,
        'ESP32WiFiCEControlsOriginalROMVerified':True,'ESP32WiFiCEUSBDriverARMVerified':True,
        'ESP32WiFiCEIPInterfaceImplemented':True,'ESP32WiFiCEIPInterfaceOriginalROMVerified':True,
        'ESP32WiFiCENetworkUIOriginalROMVerified':True,'ESP32WiFiRadioTested':False,
        'CENetworkDNSResolverOriginalROMVerified':True,'CENetworkOffSubnetRouteOriginalROMVerified':True,
        'ESP32SDKPacketTranslationHostVerified':True,'completeESP32FirmwarePacketForwardingVerified':False,
        'NetworkSetupOperationsOriginalROMVerified':True,'NetworkSetupTouchUIOriginalROMVerified':True,
        'RadioBandTuneSeekTouchOriginalROMVerified':True,'radioPhysicalTunerTested':False,
        'RadioOwnedVolumeMuteTouchOriginalROMVerified':True,'soundPhysicalAudioTested':False,
        'fullAudioArbitrationVerified':False,
        'StorageBatchesOriginalROMVerified':True,'AnimatedStatusDetailsOriginalROMVerified':True,
        'combinedIPhoneToARMDriverPathTested':True,'combinedIPhoneToOriginalCEPathTested':False,
        'iPhoneNativeHostTLSVerified':True,'iPhoneARMCoordinatedTLSVerified':True,'iPhonePhysicalTimingVerified':False,
        'fullFactoryReplacementComplete':False}
(ROOT/'integration-lab/checkpoint-validation.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps(result,indent=2))

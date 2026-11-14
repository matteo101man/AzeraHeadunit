"""Record current release evidence without equating emulation with car audio."""
from pathlib import Path
import json,hashlib,re
ROOT=Path(__file__).resolve().parents[2]
def read(path):return json.loads((ROOT/path).read_text())
out=ROOT/'usb-sky-menu/AzeraSafeMenu-v1'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
arm=read('usb-sky-menu/safe-bluetooth-routing-arm-validation.json')
assert arm['passed'] and arm['sha256']==sha(out/'AzeraScene.dll')
voice=read('usb-sky-menu/safe-voice-ui-arm-validation.json')
assert all(c['passed'] for c in voice['cases']) and voice['sha256']==arm['sha256']
menu=read('usb-sky-menu/safe-bluetooth-menu-arm-validation.json')
assert menu['passed'] and menu['sha256']==arm['sha256']
diag=read('usb-sky-menu/safe-bluetooth-diagnostics-arm-validation.json')
assert diag['passed'] and diag['sha256']==arm['sha256']
observer=read('usb-sky-menu/safe-status-observer-scene-validation.json')
assert all(c['passed'] for c in observer['cases']) and observer['sceneSha256']==arm['sha256']
native=read('analysis/emulator-tools/azera-safe-menu-bt-diagnostics-boot-result.json')
assert native['stagedHomebrewSha256']==sha(out/'MatMessage.dll') and native['freshScreenshot']
text=(ROOT/'analysis/emulator-tools/azera-safe-menu-bt-diagnostics-console.txt').read_text(errors='replace')
assert 'AZERA EMULATOR RAM PLUGIN STAGING SUCCESS' in text
oem=[line for line in text.splitlines() if 'Exception' in line and 'HGAMedia' in line]
assert not oem
installer=read('usb-sky-menu/safe-installer-native-validation.json')
assert installer['passed'] and installer['installerSHA256']==sha(out/'AzeraMenuInstall.exe')
requests=read('analysis/prototypes/bt-route-proof/original-request-route.json')
assert requests['builder']['queuedPackets']==['c90101'] and requests['PComh']['forwardedCopyDataPacket']=='c90101'
assert requests['UComH'][0]['writeFilePackets']==['c90101']
response=read('analysis/prototypes/bt-route-proof/original-mode-notification.json')
assert response['LibSystem'][0]['originalSoundGetterResult']==32 and response['LibSystem'][1]['originalSoundGetterResult']==1
assert 'e00204c9' in response['btNeo'][0]['queuedPackets']
visual=read('analysis/emulator-tools/safe-menu-bt-diagnostics-visual-review.json')
assert visual['passed'] and visual['sceneSHA256']==arm['sha256']
frame=visual['musicFrame']
integration={'passed':True,'originalROM':native['romSha256'],'loaderSHA256':sha(out/'MatMessage.dll'),
 'sceneSHA256':arm['sha256'],'ramStagingVerified':True,'oemExceptions':oem,'themeFrame':frame,
 'finalScreen':'analysis/emulator-tools/azera-safe-menu-bt-diagnostics-screen.png',
 'observed':visual['observed'],
 'directNativeWindowEventNavigationVerified':True,'rawEmulatorTouchNavigationVerified':False,
 'voiceHelperInThisRun':False,'microphoneHardwareTested':False,'physicalBluetoothAudioTested':False}
(ROOT/'usb-sky-menu/safe-native-integration-validation.json').write_text(json.dumps(integration,indent=2)+'\n')
report={'softwareRouteImplemented':True,'originalRequestContractVerified':True,'originalResponseContractVerifiedWithSyntheticPackets':True,
 'sceneARMCaseCount':len(arm['cases']),'installerARMCaseCount':len(read('usb-sky-menu/safe-installer-arm-validation.json')['cases']),
 'bluetoothMenuARMCaseCount':len(menu['cases']),
 'homebrewMusicSavedPhonesDetailsMenusImplemented':True,
 'bluetoothDiagnosticsARMCaseCount':len(diag['cases']),
 'passiveBluetoothCarTestLoggingImplemented':True,
 'receivedRadioSoundStatusObserverImplemented':True,
 'receivedStatusSceneARMCaseCount':len(observer['cases']),
 'connectedMusicPermitsSourceRequestWithUnsetModuleFlag':True,
 'bluetoothMenuHighlightIndependentOfRoutingConfirmation':True,
 'privateBluetoothProtocolFullyCaptured':False,
 'savedPhoneNamesReadOnlyImplemented':True,
 'fullPairingConnectInterfaceImplemented':False,
 'explicitRemotePlayPauseImplemented':False,'songTitleArtistImplemented':False,
 'nativeCEInstallerVerified':True,'nativeCEAppAndMissingModuleBehaviorVerified':True,
 'directNativeWindowEventNavigationVerified':True,'rawEmulatorTouchNavigationVerified':False,
 'physicalAudioRoutingVerified':False,'goalComplete':False,
 'requiredRemainingEvidence':['Verified owner-process per-device pairing/connect interface','Verified external remote Play/Pause and live phone identity/metadata interface','Real MICOM source response after Homebrew Bluetooth request','Phone song audible from car speakers with USB inserted','Repeated FM/Bluetooth switching and previous/next in car'],
 'packageHashes':{p.name:sha(p) for p in out.iterdir() if p.suffix in ('.exe','.dll')}}
(ROOT/'usb-sky-menu/bluetooth-routing-verification-status.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))

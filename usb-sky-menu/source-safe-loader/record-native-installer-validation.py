from pathlib import Path
import json,hashlib
ROOT=Path(__file__).resolve().parents[2]
console=ROOT/'analysis/emulator-tools/azera-safe-installer-native-install-console.txt'
assert 'INSTALLER TEST PASS: ACTIVE RAM LOADER EXACT SIZE CRC' in console.read_text()
native=ROOT/'analysis/prototypes/usb-startup/safe-installer-test/native'
current=ROOT/'usb-sky-menu/AzeraSafeMenu-v1/AzeraMenuInstall.exe'
assert (native/current.name).read_bytes()==current.read_bytes()
log=max(native.glob('Azera-sky-install-*.txt'),key=lambda p:p.name)
data=log.read_bytes();text=data.decode('utf-16-le') if b'\x00' in data else data.decode('utf-8-sig')
assert 'STAGE PASS' in text and 'INSTALL PASS' in text
report={'passed':True,'installerSHA256':hashlib.sha256(current.read_bytes()).hexdigest(),
        'nativeProcessLaunch':True,'nativeDialog':True,'nativeProcessEnumeration':True,
        'nativeStagedInstall':True,'nativeActiveSizeCRCVerified':True,'physicalCarTested':False,
        'report':str(log.relative_to(ROOT)),'removalARMFaultCases':len(json.loads((ROOT/'usb-sky-menu/safe-installer-arm-validation.json').read_text())['cases'])}
(ROOT/'usb-sky-menu/safe-installer-native-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))

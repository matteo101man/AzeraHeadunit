"""Seal a locally validated candidate, without touching the physical USB."""
from pathlib import Path
import hashlib,json,zipfile
HERE=Path(__file__).resolve().parent;OUT=HERE.parent/'GMarket-v2-candidate'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
manifest=json.loads((OUT/'FILES-SHA256.json').read_text())
for row in manifest['files']:assert sha(OUT/row['name'])==row['sha256']
arm=json.loads((OUT/'arm-validation.json').read_text());native=json.loads((OUT/'native-validation.json').read_text())
assert arm['passed'] and native['passed']
assert native['installationDiagnosticsSaved']
assert native['verifiedUSBOwnerCopyMethod']
assert native['manualCopyCheckerVerified']
assert arm['managerSHA256']==native['managerSHA256']==sha(OUT/'GMarketManage.exe')
loader=json.loads((OUT/'loader-validation.json').read_text());voice=json.loads((OUT/'voice-ui-validation.json').read_text());position=json.loads((OUT/'position-validation.json').read_text())
assert all(r['passed'] for report in (loader,voice) for r in report['cases']) and position['passed']
assert voice['sha256']==sha(OUT/'AzeraScene.dll')
music=json.loads((OUT/'music-spectrum-validation.json').read_text())
abi=json.loads((OUT/'music-native-abi-validation.json').read_text())
assert music['passed'] and all(c['passed'] for c in music['cases']) and music['scene_sha256']==sha(OUT/'AzeraScene.dll')
assert abi['passed'] and not abi['physical_audio_tested']
bluetooth=json.loads((OUT/'bluetooth-owner-validation.json').read_text())
assert bluetooth['passed'] and bluetooth['scene_sha256']==sha(OUT/'AzeraScene.dll')
calls=json.loads((OUT/'call-ui-validation.json').read_text());dispatch=json.loads((OUT/'BluetoothOwner/calls-validation.json').read_text())
assert calls['passed'] and calls['scene_sha256']==sha(OUT/'AzeraScene.dll') and dispatch['passed'] and dispatch['bridge_sha256']==sha(OUT/'BluetoothOwner/ABH.dll')
install=json.loads((OUT/'bluetooth-install-validation.json').read_text())
startup=json.loads((OUT/'BluetoothOwner/startup-validation.json').read_text())
assert install['passed'] and install['managerSHA256']==sha(OUT/'GMarketManage.exe') and native['ownerOriginalRestored']
assert startup['passed'] and startup['bridge_sha256']==sha(OUT/'BluetoothOwner/ABH.dll') and startup['checks']['single_owner']
archive=HERE.parent/'GMarket-v2-candidate.zip'
# Manager contains all payloads. No USB drive letter is opened or written.
names=['GMarketManage.exe','README.md','FILES-SHA256.json','arm-validation.json','native-validation.json','loader-validation.json','voice-ui-validation.json','position-validation.json']
names+=['bluetooth-owner-validation.json','bluetooth-install-validation.json','BLUETOOTH-CAPABILITIES.md','BT-INTEGRATION.md']
names+=['call-ui-validation.json']
capture=json.loads((OUT/'capture-updates-validation.json').read_text())
assert capture['passed'] and capture['scene_sha256']==sha(OUT/'AzeraScene.dll')
import shutil
shutil.copyfile(HERE/'CAPTURE-UPDATE.md',OUT/'CAPTURE-UPDATE.md')
names+=['capture-updates-validation.json','CAPTURE-UPDATE.md']
ce=json.loads((OUT/'ce-button-validation.json').read_text())
assert ce['passed'] and ce['scene_sha256']==sha(OUT/'AzeraScene.dll')
names+=['ce-button-validation.json']
names+=['music-spectrum-validation.json','music-native-abi-validation.json','MUSIC-SPECTRUM.md']
# Emulator .wav evidence stays on the PC: the car's USB music scan would list it as tracks.
names += [str(p.relative_to(OUT)).replace('\\','/') for p in sorted((OUT/'BluetoothOwner').iterdir()) if p.is_file() and p.suffix.lower() not in ('.wav','.bmp','.jpg','.png','.mp3')]
import importlib.util
spec=importlib.util.spec_from_file_location('manual_copy',HERE/'manual-copy.py')
manual=importlib.util.module_from_spec(spec);spec.loader.exec_module(manual)
names+=manual.prepare()
(OUT/'DISKA-WRITE-ACCESS.md').write_bytes((HERE/'DISKA-WRITE-ACCESS.md').read_bytes())
names+=['DISKA-WRITE-ACCESS.md']
import shutil
shutil.copyfile(OUT/'GMarketManage.exe',OUT/'GMarketRelocate.exe')
names+=['GMarketRelocate.exe','relocated-native-validation.json']
relocated=json.loads((OUT/'relocated-native-validation.json').read_text())
assert relocated['passed'] and relocated['managerSHA256']==sha(OUT/'GMarketManage.exe')
names += [str(p.relative_to(OUT)).replace('\\','/') for p in sorted((OUT/'RelocatedBluetooth').iterdir()) if p.is_file()]
with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED) as z:
 for name in names:z.write(OUT/name,'GMarket-v2-candidate/'+name)
with zipfile.ZipFile(archive) as z:
 for name in names:assert z.read('GMarket-v2-candidate/'+name)==(OUT/name).read_bytes()
report={'passed':True,'archive':str(archive),'archiveSHA256':sha(archive),'managerSHA256':sha(OUT/'GMarketManage.exe'),'sceneSHA256':sha(OUT/'AzeraScene.dll'),'zipReadbackVerified':True,'physicalCarTested':False,'usbStaged':False,'ownerAutoStarted':True,'singleOwnerStartupNativeVerified':True,'originalOwnerRestoreNativeVerified':True,'caseFamilies':len(arm['cases'])+len(loader['cases'])+len(voice['cases'])+len(bluetooth['cases'])+len(install['cases'])+len(calls['cases'])+len(dispatch['cases'])+len(music['cases'])+1,'decoderSpectrum':True,'bluetoothSpectrum':False,'earliestFirmwareLogoChanged':False}
report['installationDiagnosticsSavedNativeVerified']=True
report['verifiedUSBOwnerCopyMethodNativeVerified']=True
report['manualCopyFallbackIncluded']=True
report['manualCopyCheckerNativeVerified']=True
report['temporaryDiskAReadOnlyWorkaround']=True
report['physicalPartitionAttributeChangeTested']=False
report['guardedDiskARemount']=True
report['redirectedDiskA3StartupFallback']=True
report['redirectedStartupNativeVerified']=True
assert relocated['checks']['liveCollector'] and relocated['checks']['startupRegistryCaptured'] and relocated['checks']['runtimeLogCollected']
report['relocationStartupDiagnostics']=True
report['liveReadOnlyCollectionNativeVerified']=True
assert relocated['checks']['runtimeLoggingEnabled']
report['relocationRuntimeLoggingControlNativeVerified']=True
assert all(arm['runtimeLogging'].values())
report['runtimeLogging']=arm['runtimeLogging']
report['captureDerivedFeaturesValidated']=True
report['caseFamilies']+=len(capture['cases'])
report['caseFamilies']+=len(relocated['checks'])
(OUT/'package-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

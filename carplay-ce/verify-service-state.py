"""Verify resident service ARM/CE evidence without implying USB migration."""
from pathlib import Path
import hashlib,json,struct
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
arm_path=HERE/'build/service-state-tests/validation.json';arm=json.loads(arm_path.read_text())
assert arm['passed'] and arm['compiledARM'] and arm['groups']==14 and arm['serviceStateBytes']==128 and arm['busContextBytes']==24
for name,digest in arm['sourceSHA256'].items():assert sha(ROOT/name)==digest,name
assert sha(arm_path.parent/'harness.elf')==arm['armSHA256']
path=HERE/'build/service-native-tests/native-validation.json';proof=json.loads(path.read_text())
assert proof['passed'] and proof['residentServiceAndActualUITested'] and proof['separateCEBackendProcessTested']
assert not proof['USBReceiverServiceIntegrated'] and not proof['physicalCarTested'] and not proof['privateExceptions']
assert proof['producerSHA256']==sha(HERE/'tests/run_service_native.py')
assert proof['baseRunnerSHA256']==sha(ROOT/'usb-sky-menu/source-replacement/run-native.py')
for name,digest in proof['serviceSourceSHA256'].items():assert sha(ROOT/name)==digest,name
ui_root=ROOT/'usb-sky-menu/source-replacement'
for name,digest in proof['sourceFilesSHA256'].items():assert sha(ui_root/name)==digest,name
fixture=Path(proof['serviceFixture']);share=fixture/'share'
raw=list(struct.unpack('<32I',(share/'service-ui-info.bin').read_bytes()))
assert raw==proof['ServiceResults'] and raw[:2]==[0x52535a41,1] and raw[2:15]==[1]*13 and not any(raw[15:])
child=list(struct.unpack('<16I',(share/'service-child-info.bin').read_bytes()))
assert child[:2]==[0x43425a41,1] and child[2:10]==[1]*8 and not any(child[10:])
assert (share/'result.txt').read_text(encoding='utf-16')=='PASS standalone original-ROM lifecycle and IPC 32 checks 000003BF'
assert sha(share/'GMarket.exe')==proof['executableSHA256']==sha(ROOT/'usb-sky-menu/GMarket-replacement-v1-candidate/GMarket.exe')
boot=proof['boot'];assert boot['stoppedOnPrivateCompletion'] and not boot['fatalReported']
assert boot['romSha256']==boot['originalROMSha256']=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c' and boot['privateROMImage'] is None
parent=(fixture/'collector.c').read_text();backend=(fixture/'child/collector.c').read_text()
assert 'cp_ce_service_worker_start(&resident,71,1,0)' in parent and 'srv_probe(app,controller)' in parent
assert 'CeServiceBackendProbe.exe' in parent and 'cp_ce_service_join(&client' in backend
assert 'policy.window_until==deadline' in backend and 'cp_service_enroll(client.shared' in backend
artifacts={n:sha(share/n) for n in ['GMarket.exe','AzeraUsbStartupProbe.exe','CeServiceBackendProbe.exe','service-ui-info.bin','service-child-info.bin','result.txt']}
report=dict(passed=True,producerSHA256=sha(Path(__file__)),ARMProofSHA256=sha(arm_path),nativeProofSHA256=sha(path),ARMGroups=14,originalROM=boot['romSha256'],residentServiceAndActualUITested=True,separateCEBackendProcessTested=True,pairingBeforeBackendAttachTested=True,deadlineNotExtendedOnAttach=True,waitingAfterBackendDetachTested=True,cooperativeServiceShutdownTested=True,USBReceiverServiceIntegrated=False,productionStartupIntegrated=False,realAuthenticationTested=False,physicalPhoneTested=False,fixture=str(fixture),artifacts=artifacts,scope='Resident worker and private policy bus with actual UI, separate synthetic CE backend, no USB receiver migration or real phone.')
(path.parent/'checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

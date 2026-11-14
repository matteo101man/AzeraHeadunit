"""Pin actual host binaries, bounded config tests and original-ROM startup."""
from pathlib import Path
import hashlib,json,struct
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
build_path=HERE/'build/service-host/build.json';build=json.loads(build_path.read_text());assert build['passed'] and build['compiledARM'] and build['originalROMImportsVerified'] and not build['automaticProvisioning'] and not build['USBRegistrationEnabled']
for name,h in build['sourceSHA256'].items():assert sha(ROOT/name)==h,name
for item in build['executables']:assert sha(build_path.parent/item['file'])==item['sha256']
arm_path=HERE/'build/host-config-tests/validation.json';arm=json.loads(arm_path.read_text());assert arm['passed'] and arm['compiledARM'] and arm['groups']==7 and not arm['defaultEnabled']
for name,h in arm['sourceSHA256'].items():assert sha(ROOT/name)==h,name
assert sha(arm_path.parent/'harness.elf')==arm['armSHA256']
binding_path=HERE/'build/host-binding-tests/validation.json';binding=json.loads(binding_path.read_text());assert binding['passed'] and binding['compiledARM'] and binding['groups']==8
for name,h in binding['sourceSHA256'].items():assert sha(ROOT/name)==h,name
assert sha(binding_path.parent/'harness.elf')==binding['armSHA256']
native_path=HERE/'build/host-native-tests/native-validation.json';native=json.loads(native_path.read_text());assert native['passed'] and native['stableBytesVerified'] and not native['postDispatchExceptions']
for name,h in native['sourceSHA256'].items():assert sha(ROOT/name)==h,name
fixture=Path(native['run']);share=fixture/'share';values=list(struct.unpack('<32I',(share/'host-test-info.bin').read_bytes()))
assert values==native['results'] and values[:2]==[0x48535a41,1] and values[2:16]==[1]*14
assert values[16] and values[17] and values[16]!=values[17] and values[18] and values[19]==7 and not any(values[20:])
child=list(struct.unpack('<16I',(share/'service-child-info.bin').read_bytes()));assert child==native['backendResults'] and child[:2]==[0x43425a41,1] and child[2:10]==[1]*8 and not any(child[10:])
for item in build['executables']:assert sha(share/item['file'])==item['sha256']
for letter in ['a','b']:assert (share/'private-identity'/f'carplay-{letter}.db').read_bytes()==(share/f'seed-{letter}.bin').read_bytes() and not (share/'empty-private'/f'carplay-{letter}.db').exists()
boot=native['boot'];assert boot['stoppedOnPrivateCompletion'] and not boot['fatalReported'] and boot['privateROMImage'] is None
assert boot['romSha256']==boot['originalROMSha256']=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
assert not native['USBReceiverInThisRun'] and not native['actualAuthenticationTested'] and not native['physicalPhoneTested']
assert 'cp_store_provision(' not in (HERE/'service-host.c').read_text() and 'cp_store_enroll(' not in (HERE/'service-host.c').read_text()
assert 'CreateEventW(0,1,0,CP_HOST_STOP)' in (HERE/'service-stop.c').read_text() and 'existed==183' in (HERE/'service-stop.c').read_text()
report=dict(passed=True,producerSHA256=sha(Path(__file__)),buildReportSHA256=sha(build_path),ARMProofSHA256=sha(arm_path),nativeProofSHA256=sha(native_path),configARMGroups=7,bindingARMGroups=8,bindingARMProofSHA256=sha(binding_path),nativeBindingFlags=values[19],nativeStartupChecks=14,separateBackendChecks=8,originalROM=boot['romSha256'],executables=build['executables'],manualStartupBundleTested=True,defaultDisabled=True,identityAutoProvisioning=False,USBRegistrationEnabled=False,bootInstallationEnabled=False,USBReceiverInThisRun=False,actualAuthenticationTested=False,physicalPhoneTested=False,scope='Actual standalone host/start/stop executables, UI restart, typed config and existing fixture store; synthetic private-bus backend, no actual USB/phone or installed boot hook.')
(native_path.parent/'checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

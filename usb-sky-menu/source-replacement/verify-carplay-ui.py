"""Pin the app/policy evidence; this does not certify a USB/media receiver."""
from pathlib import Path
import hashlib,json,shutil,struct

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
OUT=HERE.parent/'GMarket-replacement-v1-candidate'
BUILD=HERE/'build/carplay-ui-tests'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
read=lambda p:json.loads(p.read_text())

def pins(report,key,base):
    for name,digest in report[key].items():
        assert sha(base/name)==digest,'Stale source: '+name

policy_path=ROOT/'carplay-ce/build/app-control-tests/validation.json'
policy=read(policy_path)
assert policy['passed'] and policy['compiledARM'] and policy['groups']==13
pins(policy,'sourceSHA256',ROOT)
assert sha(policy_path.parent/'harness.elf')==policy['armSHA256']
ui=read(BUILD/'validation.json')
assert ui['passed'] and ui['compiledARM'] and ui['groups']==10
pins(ui,'source_sha256',HERE)
assert sha(HERE/'validate-carplay-ui.py')==ui['producerSHA256']
assert sha(HERE/'validate-phone-ui.py')==ui['baseValidatorSHA256']
assert sha(HERE/'build/phone-ui-tests/collector.elf')==ui['fixtureELFSHA256']
assert not ui['receiverPolicyHookIntegrated'] and not ui['physicalPhoneTested']
for name in ['app-control.c','app-control.h']:
    assert (ROOT/'carplay-ce'/name).read_bytes()==(HERE/'runtime/carplay'/name).read_bytes()
build=read(OUT/'build-validation.json')
pins(build,'sourceFilesSHA256',HERE)
assert build['originalROMImportsVerified'] and not build['takeoverEnabled']
assert sha(OUT/'GMarket.exe')==build['sha256']
native=read(OUT/'native-validation.json')
assert native['passed'] and native['nativeCarPlayUIPolicyTested']
assert native['CarPlayPolicyFixtureOnly'] and not native['nativeUSBReceiverIntegrated']
assert not native['physicalCarTested'] and not native['privateExceptions']
assert native['executableSHA256']==build['sha256']
pins(native,'sourceFilesSHA256',HERE)
pins(native,'policySourceSHA256',ROOT)
assert sha(HERE/'run-carplay-ui-native.py')==native['producerSHA256']
assert sha(HERE/'run-native.py')==native['baseRunnerSHA256']
boot=native['boot']
assert boot['stoppedOnPrivateCompletion'] and not boot['fatalReported']
assert boot['romSha256']==boot['originalROMSha256']=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'

# Preserve overwritten native-run artifacts before another fixture uses the share.
frames=Path(boot['capturedFrames'])
archive=BUILD/'native'/frames.name
fixture=ROOT/'analysis/prototypes/usb-startup/gmarket-replacement-test'
files={
    'native-validation.json':OUT/'native-validation.json',
    'build-validation.json':OUT/'build-validation.json',
    'GMarket.exe':OUT/'GMarket.exe',
    'probe.c':fixture/'collector.c',
    'probe.exe':fixture/'share/AzeraUsbStartupProbe.exe',
    'carplay-ui-info.bin':fixture/'share/carplay-ui-info.bin',
    'result.txt':fixture/'share/result.txt',
    'boot.log':ROOT/'analysis/emulator-tools/azera-gmarket-replacement-standalone-boot.log',
    'console.txt':OUT/'native-console.txt',
}
archive.mkdir(parents=True,exist_ok=True)
for name,path in files.items():
    dest=archive/name
    if dest.exists():assert sha(dest)==sha(path),'Archive collision: '+name
    else:shutil.copyfile(path,dest)
raw=list(struct.unpack('<32I',(archive/'carplay-ui-info.bin').read_bytes()))
assert raw==native['CarPlayUIResults'] and raw[:2]==[0x55435a41,1]
assert raw[2:11]==[1]*9 and not any(raw[11:])
assert (archive/'result.txt').read_text(encoding='utf-16')==native['guestCompletedSettingsChecks']
assert native['guestCompletedSettingsChecks'].startswith('PASS') and native['guestCompletedSettingsChecks'].endswith(' checks 000003BF')
probe=(archive/'probe.c').read_text()
assert 'cp_publish_worker' in probe and 'cp_ce_app_poll' in probe and 'cp_commands!=2' in probe

report=dict(passed=True,policyGroups=13,uiGroups=10,nativeCarPlayUIPolicyTested=True,
    nativeUSBReceiverIntegrated=False,physicalPhoneTested=False,projectionTested=False,
    originalROM=boot['romSha256'],executableSHA256=build['sha256'],
    policyReportSHA256=sha(policy_path),uiReportSHA256=sha(BUILD/'validation.json'),
    producerSHA256=sha(Path(__file__)),archive=str(archive.relative_to(ROOT)),
    artifacts={name:sha(archive/name) for name in files},
    scope='Actual standalone UI and CE public policy publisher. USB receiver startup, authentication credentials and media projection remain separate unfinished work.')
(BUILD/'verified.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))

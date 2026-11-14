"""Verify composite model/build integrity without claiming native CE acceptance."""
from pathlib import Path
import hashlib,json
HERE=Path(__file__).resolve().parent;TOOLS=HERE.parent;ROOT=TOOLS.parents[1]
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
model_path=HERE/'build/validation.json';build_path=TOOLS/'carplay-composite-host/build-validation.json'
model=json.loads(model_path.read_text());build=json.loads(build_path.read_text())
assert model['passed'] and model['baselineChecks']==4410 and model['compositeChecks']==1038 and model['checks']==5448
for n,h in model['sourceSHA256'].items():assert sha(ROOT/n)==h,n
assert sha(HERE/'build/test-model.exe')==model['executableSHA256']
assert (HERE/'descriptors.h').read_bytes()==(TOOLS/'carplay-usb/descriptors.h').read_bytes()
assert build['passed'] and build['otherHostsUnchanged'] and build['compositeControlVerb']==11 and build['simultaneousIAP2AndNCMModel']
assert not build['nativeCompositeReceiverTested'] and not build['originalHCDEnumerationTested']
for n,h in build['inputSHA256'].items():assert sha(TOOLS/n)==h,n
assert sha(Path(build['privateHost']))==build['privateHostSHA256']
for name,path in {'normal':'cerf-source/build/Release/Win32/cerf.exe','microphone':'microphone-host/cerf.exe','radio':'radio-host/cerf.exe','brightness':'brightness-host/cerf.exe','vehicle':'vehicle-host/cerf.exe','carplay':'carplay-host/cerf.exe'}.items():assert sha(TOOLS/path)==build['otherHostSHA256'][name],name
report=dict(passed=True,producerSHA256=sha(Path(__file__)),modelProofSHA256=sha(model_path),hostBuildSHA256=sha(build_path),modelChecks=5448,compositeChecks=1038,originalHostsUnchanged=6,simultaneousModelImplemented=True,nativeCompositeReceiverTested=False,physicalPhoneTested=False,nativeCarPlaySessionEstablished=False)
(HERE/'build/checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

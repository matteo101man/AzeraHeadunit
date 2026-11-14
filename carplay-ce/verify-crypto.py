"""Revalidate current raw primitive and original-ROM evidence without rebooting."""
from pathlib import Path
import hashlib,json,struct
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;OUT=HERE/'build/crypto-tests'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def checked(path):
 j=json.loads(path.read_text());assert j['passed'],path
 for name,digest in j['sourceSHA256'].items():assert sha(ROOT/name)==digest,'Stale evidence: '+name
 return j
arm=checked(OUT/'validation.json');build=checked(HERE/'build/crypto/build.json');native=checked(OUT/'native-validation.json')
assert arm['compiledARM'] and build['compiledARM'] and arm['backendSourcesUnmodified'] and native['backendSourcesUnmodified']
assert arm['backendCommit']==build['backendCommit']=='ab2b16dd619ad5f6979a4fbe69cfa324a6fcc35f'
assert sha(Path(build['archive']))==build['archiveSHA256']
assert sha(OUT/'harness.elf')==arm['armSHA256']
assert arm['comparisons']==dict(sha512=15,hmac=15,hkdf=19,xPublic=6,xShared=6,edPublic=5,edSign=5,edVerify=5,seal=11,open=11,tampered=49,invalid=20)
share=Path(native['run'])/'share';raw=list(struct.unpack('<32I',(share/'crypto-info.bin').read_bytes()))
assert raw==native['results'] and raw[:2]==[0x43525a41,1] and raw[2:12]==[0]*10 and raw[12:20]==[1]*8
expected=(share/'crypto-expected.bin').read_bytes();actual=(share/'crypto-output.bin').read_bytes()
assert actual==expected and len(actual)==native['expectedBytes']==raw[20] and raw[21]==1 and not any(raw[22:])
assert sha(share/'crypto-output.bin')==native['capturedOutputSHA256'] and native['independentReferenceBytesMatched']
assert native['stableBytesVerified'] and native['originalROMImportsVerified'] and not native['postDispatchExceptions']
boot=native['boot'];assert boot['stoppedOnPrivateCompletion'] and not boot['fatalReported'] and not boot['stoppedOnPrivateException']
original=sha(ROOT/'analysis/firmware/original-os.nb0');assert boot['romSha256']==boot['originalROMSha256']==original
assert native['CeGenRandomCallsSucceeded'] and native['deterministicFixtureKeysOnly']
for flag in ['entropyQualityProven','pairingVerified','normalAppIntegrated','physicalPhoneTested']:assert not native[flag]
report=dict(passed=True,producerSHA256=sha(Path(__file__)),ARMProofSHA256=sha(OUT/'validation.json'),buildProofSHA256=sha(HERE/'build/crypto/build.json'),nativeProofSHA256=sha(OUT/'native-validation.json'),nativeRun=native['run'],independentReferenceBytesVerified=True,nativePrimitiveOperations=10,nativeOutputBytes=len(actual),nativeForgeryAndLowOrderKeyRejection=True,outputErasureVerified=True,originalROMUnchanged=True,CeGenRandomSuccessObserved=True,entropyQualityProven=False,pairingVerified=False,normalAppIntegrated=False,physicalPhoneTested=False)
(OUT/'checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

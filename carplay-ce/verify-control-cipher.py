"""Verify current ARM and native pair-verify/cipher interoperability evidence."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;OUT=HERE/'build/control-cipher-tests'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def checked(path):
 j=json.loads(path.read_text());assert j['passed'],path
 for name,digest in j['sourceSHA256'].items():assert sha(ROOT/name)==digest,'Stale evidence: '+name
 return j
arm=checked(OUT/'validation.json');native=checked(OUT/'native-validation.json');pair=checked(HERE/'build/pair-verify-tests/validation.json')
assert arm['compiledARM'] and arm['groups']==14 and arm['independentOutputRecords']==40 and arm['independentInputRecords']==33 and arm['coupledPairVerifyHandshake']
assert sha(OUT/'harness.elf')==arm['armSHA256'] and pair['compiledARM'] and pair['independentPhoneHandshakes']==8
share=Path(native['run'])/'share';raw=list(struct.unpack('<32I',(share/'cipher-info.bin').read_bytes()))
assert raw==native['results'] and raw[:2]==[0x45435a41,1] and raw[2:9]==[1]*7 and raw[9:12]==[4,81951,65535] and raw[12]>8 and raw[13]==8 and raw[14:19]==[1]*5 and not any(raw[19:])
for actual,expected in [('pair-M2.out','pair-M2.expected'),('pair-M4.out','pair-M4.expected'),('cipher-output.bin','cipher-output.expected')]:assert (share/actual).read_bytes()==(share/expected).read_bytes()
assert len((share/'cipher-output.bin').read_bytes())==native['outputBytes']==82095
assert native['nativePairVerifyAndCipherHandoff'] and native['independentExpectedBytesMatched'] and native['stableBytesVerified'] and native['originalROMImportsVerified'] and not native['postDispatchExceptions']
boot=native['boot'];assert boot['stoppedOnPrivateCompletion'] and not boot['fatalReported'] and not boot['stoppedOnPrivateException']
assert boot['romSha256']==boot['originalROMSha256']==sha(ROOT/'analysis/firmware/original-os.nb0')
for flag in ['realCredentialsUsed','RTSPTransportIntegrated','nativeUSBEncryptedControlTested','physicalPhoneTested']:assert not native[flag]
assert native['fixtureEntropyAndLookupOnly']
subprocess.run([sys.executable,str(HERE/'verify-crypto.py')],check=True,stdout=subprocess.DEVNULL)
report=dict(passed=True,producerSHA256=sha(Path(__file__)),ARMProofSHA256=sha(OUT/'validation.json'),nativeProofSHA256=sha(OUT/'native-validation.json'),pairVerifyARMProofSHA256=sha(HERE/'build/pair-verify-tests/validation.json'),cryptoCheckpointSHA256=sha(HERE/'build/crypto-tests/checkpoint.json'),nativeRun=native['run'],nativePairVerifyHandshake=True,plaintextM4CommitRequired=True,nativeDirectionalCipherKeysVerified=True,oneTimeKeyHandoffVerified=True,independentNativeEncryptedBytes=82095,nativeInputRecords=4,nativeOutputRecords=8,secretErasureVerified=True,originalROMUnchanged=True,RTSPTransportIntegrated=False,nativeUSBEncryptedControlTested=False,realCredentialsUsed=False,physicalPhoneTested=False)
(OUT/'checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

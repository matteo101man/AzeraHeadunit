"""Verify the current bounded SRP backend and native CE interoperability."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;OUT=HERE/'build/srp-tests'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def checked(path):
 j=json.loads(path.read_text());assert j['passed'],path
 for name,digest in j['sourceSHA256'].items():assert sha(ROOT/name)==digest,'Stale evidence: '+name
 return j
build=checked(HERE/'build/srp/build.json');arm=checked(OUT/'validation.json');native=checked(OUT/'native-validation.json')
assert build['backendCommit']=='7bea48e5e850ab4cafbe68d3765cdaba13a86d6f' and build['BR_CT_MUL15']==1 and build['freestanding'] and not build['heapUsed'] and not build['constantTimeTargetProven']
assert sha(Path(build['archive']))==build['archiveSHA256']
assert arm['compiledARM'] and arm['groups']==8 and arm['contextBytes']==17788 and arm['independentSuccessfulExchanges']==4 and not arm['heapUsed'] and sha(OUT/'harness.elf')==arm['armSHA256']
backend=HERE/'third_party/bearssl';r=subprocess.run(['git','-C',str(backend),'rev-parse','HEAD'],check=True,capture_output=True,text=True);assert r.stdout.strip()==build['backendCommit'];subprocess.run(['git','-C',str(backend),'diff','HEAD','--exit-code'],check=True,stdout=subprocess.DEVNULL)
share=Path(native['run'])/'share';values=list(struct.unpack('<32I',(share/'srp-info.bin').read_bytes()))
assert values==native['results'] and values[:3]==[0x52535a41,1,0] and values[3:5]==[1,0] and values[5:10]==[1]*5 and values[10]>0 and values[11]>0 and values[12:14]==[17788,1] and not any(values[14:])
actual=(share/'srp-output.bin').read_bytes();assert len(actual)==512 and actual==(share/'srp-output.expected').read_bytes()
assert native['independentOutputMatched'] and native['independentOutputBytes']==512 and native['nativeSRPVerified'] and native['nativeSecretRetirementVerified'] and native['stableBytesVerified'] and native['originalROMImportsVerified'] and not native['postDispatchExceptions']
assert native['emulatedBeginGuestMilliseconds']==values[10] and native['emulatedVerifyGuestMilliseconds']==values[11]
for flag in ['physicalPerformanceMeasured','constantTimeTargetProven','realCredentialsUsed','pairSetupTLVImplemented','physicalPhoneTested']:assert not native[flag]
boot=native['boot'];assert boot['stoppedOnPrivateCompletion'] and not boot['stoppedOnPrivateException'] and not boot['fatalReported']
assert boot['romSha256']==boot['originalROMSha256']==sha(ROOT/'analysis/firmware/original-os.nb0') and boot['privateROMImage'] is None
subprocess.run([sys.executable,str(HERE/'verify-crypto.py')],check=True,stdout=subprocess.DEVNULL)
report=dict(passed=True,producerSHA256=sha(Path(__file__)),buildProofSHA256=sha(HERE/'build/srp/build.json'),ARMProofSHA256=sha(OUT/'validation.json'),nativeProofSHA256=sha(OUT/'native-validation.json'),cryptoCheckpointSHA256=sha(HERE/'build/crypto-tests/checkpoint.json'),nativeRun=native['run'],backendCommit=build['backendCommit'],ARMGroups=8,independentARMExchanges=4,nativeIndependentSRPExchange=True,independentNativeOutputBytes=512,contextBytes=17788,heapUsed=False,secretRetirementVerified=True,originalROMUnchanged=True,pairSetupTLVImplemented=False,persistentEnrollmentIntegrated=False,normalAppIntegrated=False,constantTimeTargetProven=False,physicalPhoneTested=False)
(OUT/'checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

"""Verify current identity/controller persistence and original-ROM evidence."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys,uuid
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;OUT=HERE/'build/pair-store-tests'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def checked(path):
 j=json.loads(path.read_text());assert j['passed'],path
 for name,digest in j['sourceSHA256'].items():assert sha(ROOT/name)==digest,'Stale evidence: '+name
 return j
arm=checked(OUT/'validation.json');native=checked(OUT/'native-validation.json')
assert arm['compiledARM'] and arm['groups']==17 and arm['contextBytes']==3776 and arm['slotBytes']==1280 and arm['controllers']==8 and arm['independentPairVerifyHandshakes']==3
assert sha(OUT/'harness.elf')==arm['armSHA256']
share=Path(native['run'])/'share';values=list(struct.unpack('<32I',(share/'store-info.bin').read_bytes()))
assert values==native['results'] and values[:2]==[0x53505a41,1] and values[2:19]==[1]*17 and values[19:21]==[3776,1280] and not any(values[21:])
pairs=[('pair-M2.out','pair-M2.expected'),('pair-M4.out','pair-M4.expected'),('pair-read.out','pair-read.expected'),('pair-write.out','pair-write.expected'),('carplay-a.db','carplay-a.expected'),('carplay-b.db','carplay-b.expected')]
for actual,expected in pairs:assert (share/actual).read_bytes()==(share/expected).read_bytes(),actual
for name,generation,count in [('carplay-a.db',3,0),('carplay-b.db',4,1)]:
 p=(share/name).read_bytes();assert len(p)==1280 and p[:8]==b'AZCPDB01' and struct.unpack_from('<4I',p,8)==(1,generation,count,36)
 identifier=p[24:60].decode();assert str(uuid.UUID(identifier))==identifier and uuid.UUID(identifier).version==4
 assert p[60:120]==b'\0'*60 and p[120:152]==bytes(range(1,33)) and p[1216:]==hashlib.sha512(p[:1216]).digest()
 assert p[152+132*count:1216]==b'\0'*(1064-132*count)
 if count:assert struct.unpack_from('<I',p,152)==(5,) and p[156:161]==b'phone' and p[161:252]==b'\0'*91 and p[252:284]==(share/'controller-key.bin').read_bytes()
assert native['stableBytesVerified'] and native['originalROMImportsVerified'] and native['independentFilesMatched'] and native['expectedComparisons']==6 and native['persistedGenerations']==[3,4] and not native['postDispatchExceptions']
for flag in ['nativeStoreReloadTested','nativePairVerifyAfterReloadTested','nativeRevocationAfterReloadTested','nativeCorruptionRefusalTested','explicitFixtureRestorationOnly']:assert native[flag]
for flag in ['realCredentialsUsed','secureStorageAtRest','normalAppIntegrated','physicalPhoneTested','powerLossTested','entropyQualityProven']:assert not native[flag]
assert native['CeGenRandomCalls']==2
boot=native['boot'];assert boot['stoppedOnPrivateCompletion'] and not boot['stoppedOnPrivateException'] and not boot['fatalReported']
assert boot['romSha256']==boot['originalROMSha256']==sha(ROOT/'analysis/firmware/original-os.nb0') and boot['privateROMImage'] is None
subprocess.run([sys.executable,str(HERE/'verify-crypto.py')],check=True,stdout=subprocess.DEVNULL)
report=dict(passed=True,producerSHA256=sha(Path(__file__)),ARMProofSHA256=sha(OUT/'validation.json'),nativeProofSHA256=sha(OUT/'native-validation.json'),cryptoCheckpointSHA256=sha(HERE/'build/crypto-tests/checkpoint.json'),nativeRun=native['run'],ARMGroups=17,ARMIndependentPairVerifyHandshakes=3,nativePairVerifyAfterStoreReload=True,nativeControllerRevocationAfterStoreReload=True,nativeCorruptionRefusedWithoutReprovision=True,nativeExpectedFileComparisons=6,contextBytes=3776,slotBytes=1280,maxControllers=8,secretAndHandleRetirementVerified=True,originalROMUnchanged=True,realCredentialsUsed=False,secureStorageAtRest=False,powerLossTested=False,entropyQualityProven=False,pairSetupEnrollmentImplemented=False,normalAppIntegrated=False,physicalPhoneTested=False)
(OUT/'checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

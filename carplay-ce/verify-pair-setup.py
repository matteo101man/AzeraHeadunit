"""Verify current M1..M6 enrollment, native durable save and subsequent pairing."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;OUT=HERE/'build/pair-setup-tests'
sys.path.insert(0,str(HERE/'tests'))
from pair_setup_vectors import decode,fixture_identity,public,hkdf
from cryptography.hazmat.primitives.asymmetric import ed25519
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def checked(path):
 j=json.loads(path.read_text());assert j['passed'],path
 for name,digest in j['sourceSHA256'].items():assert sha(ROOT/name)==digest,'Stale evidence: '+name
 return j
arm=checked(OUT/'validation.json');native=checked(OUT/'native-validation.json');assert arm['compiledARM'] and arm['groups']==12 and arm['contextBytes']==39096 and arm['independentSetupMessages']==6
assert arm['persistentEnrollmentIntegrated'] and arm['pairVerifyAfterEnrollmentAndReload'] and arm['standardPersistentOnly'] and not arm['transientModeImplemented'] and not arm['RTSPIntegrated'] and sha(OUT/'harness.elf')==arm['armSHA256']
share=Path(native['run'])/'share';values=list(struct.unpack('<32I',(share/'setup-info.bin').read_bytes()))
assert values==native['results'] and values[:2]==[0x45505a41,1] and values[2:19]==[1]*17 and values[19:21]==[39096,3776] and not any(values[21:])
pairs=[*[('setup-'+n+'.out','setup-'+n+'.expected') for n in ['M2','M4','M6']],('setup-key.out','setup-key.expected'),('verify-M2.out','verify-M2.expected'),('verify-M4.out','verify-M4.expected'),('verify-keys.out','verify-keys.expected'),('carplay-a.db','carplay-a.expected'),('carplay-b.db','carplay-b.expected')]
for actual,expected in pairs:assert (share/actual).read_bytes()==(share/expected).read_bytes(),actual
key=(share/'setup-key.out').read_bytes();identifier,seed=fixture_identity();phone=ed25519.Ed25519PrivateKey.from_private_bytes(bytes(range(33,65)));accessory=ed25519.Ed25519PrivateKey.from_private_bytes(seed)
encrypt=hkdf(key,b'Pair-Setup-Encrypt-Salt',b'Pair-Setup-Encrypt-Info')
for name,nonce,who,sign_salt,sign_info,expected_id in [('setup-M5.bin',b'PS-Msg05',phone,b'Pair-Setup-Controller-Sign-Salt',b'Pair-Setup-Controller-Sign-Info',b'phone'),('setup-M6.out',b'PS-Msg06',accessory,b'Pair-Setup-Accessory-Sign-Salt',b'Pair-Setup-Accessory-Sign-Info',identifier)]:
 fields=decode((share/name).read_bytes());assert fields[6] in [b'\5',b'\6'];sub=decode(ChaCha20Poly1305(encrypt).decrypt(b'\0'*4+nonce,fields[5],b''));assert sub[1]==expected_id and sub[3]==public(who)
 who.public_key().verify(sub[10],hkdf(key,sign_salt,sign_info)+sub[1]+sub[3])
for name,generation,count in [('carplay-a.db',1,0),('carplay-b.db',2,1)]:
 p=(share/name).read_bytes();assert len(p)==1280 and p[:8]==b'AZCPDB01' and struct.unpack_from('<4I',p,8)==(1,generation,count,len(identifier)) and p[24:60]==identifier and p[60:120]==b'\0'*60 and p[120:152]==seed and p[1216:]==hashlib.sha512(p[:1216]).digest()
 assert p[152+132*count:1216]==b'\0'*(1064-132*count)
 if count:assert struct.unpack_from('<I',p,152)==(5,) and p[156:161]==b'phone' and p[161:252]==b'\0'*91 and p[252:284]==public(phone)
assert native['stableBytesVerified'] and native['originalROMImportsVerified'] and native['independentFilesMatched'] and native['expectedComparisons']==9 and native['persistedGenerations']==[1,2] and not native['postDispatchExceptions']
for flag in ['nativeStandardEnrollmentTested','nativeDurableControllerSaveTested','nativePairVerifyAfterEnrollmentAndReload','M6CommitBeforeKeyClaimVerified','secretAndHandleRetirementVerified']:assert native[flag]
for flag in ['realCredentialsUsed','RTSPIntegrated','nativeUSBEnrollmentTested','normalAppIntegrated','physicalPhoneTested']:assert not native[flag]
boot=native['boot'];assert boot['stoppedOnPrivateCompletion'] and not boot['stoppedOnPrivateException'] and not boot['fatalReported'];assert boot['romSha256']==boot['originalROMSha256']==sha(ROOT/'analysis/firmware/original-os.nb0') and boot['privateROMImage'] is None
for verifier in ['verify-srp.py','verify-pair-store.py']:subprocess.run([sys.executable,str(HERE/verifier)],check=True,stdout=subprocess.DEVNULL)
report=dict(passed=True,producerSHA256=sha(Path(__file__)),ARMProofSHA256=sha(OUT/'validation.json'),nativeProofSHA256=sha(OUT/'native-validation.json'),srpCheckpointSHA256=sha(HERE/'build/srp-tests/checkpoint.json'),storeCheckpointSHA256=sha(HERE/'build/pair-store-tests/checkpoint.json'),nativeRun=native['run'],ARMGroups=12,standardM1ThroughM6Implemented=True,nativePersistentEnrollmentTested=True,nativePairVerifyAfterEnrollmentAndReload=True,nativeIndependentFileComparisons=9,independentControllerAndAccessorySignaturesVerified=True,M6CommitBeforeKeyClaimVerified=True,secretAndHandleRetirementVerified=True,originalROMUnchanged=True,contextBytes=39096,RTSPIntegrated=False,nativeUSBEnrollmentTested=False,normalAppIntegrated=False,transientModeImplemented=False,MFi4EnvelopeImplemented=False,realCredentialsUsed=False,physicalPhoneTested=False)
(OUT/'checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

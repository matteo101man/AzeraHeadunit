"""Verify opt-in RTSP/TCP enrollment and preserved native USB control behavior."""
from pathlib import Path
import hashlib,json,plistlib,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;OUT=HERE/'build/enrollment-channel-tests'
sys.path.insert(0,str(HERE/'tests'))
from pair_setup_vectors import vectors,decode,public,hkdf
from info_native_vectors import PROFILE
from cryptography.hazmat.primitives.asymmetric import ed25519,x25519
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
arm_only='--arm-only' in sys.argv
transport_path=HERE/'build/control-channel-ip6-tests/validation.json';transport=json.loads(transport_path.read_text());assert transport['passed'] and transport['compiledARM'] and transport['groups']==11
for name,digest in transport['sourceSHA256'].items():assert sha(ROOT/name)==digest,name
assert sha(transport_path.parent/'harness.elf')==transport['armSHA256']
proof=json.loads((OUT/'validation.json').read_text());assert proof['passed'] and proof['compiledARM'] and proof['groups']==11 and proof['contextBytes']==transport['contextBytes'] and proof['referenceResponseComparisons']==13
for name,digest in proof['sourceSHA256'].items():assert sha(ROOT/name)==digest,'Stale evidence: '+name
assert sha(OUT/'harness.elf')==proof['armSHA256']
wire=(OUT/'wire.bin').read_bytes();assert wire==(OUT/'wire.expected').read_bytes() and len(wire)==proof['wireBytes']==1637 and sha(OUT/'wire.bin')==proof['wireSHA256']==proof['expectedWireSHA256']
v=vectors();offset=0
def response(seq):
 global offset
 end=wire.index(b'\r\n\r\n',offset)+4;lines=wire[offset:end-4].split(b'\r\n');assert lines[0]==b'RTSP/1.0 200 OK';fields={k.lower():value.strip() for k,value in (line.split(b':',1) for line in lines[1:])};assert fields[b'cseq']==str(seq).encode();total=end+int(fields[b'content-length']);body=wire[end:total];assert len(body)==int(fields[b'content-length']);offset=total;return body
assert response(1)==v['M2'] and response(3)==v['M4'];m6=decode(response(5));assert m6[6]==b'\6';sub=decode(ChaCha20Poly1305(v['encrypt']).decrypt(b'\0'*4+b'PS-Msg06',m6[5],b''));assert sub[1]==v['identifier'] and sub[3]==public(ed25519.Ed25519PrivateKey.from_private_bytes(v['seed']));ed25519.Ed25519PublicKey.from_public_bytes(sub[3]).verify(sub[10],hkdf(v['key'],b'Pair-Setup-Accessory-Sign-Salt',b'Pair-Setup-Accessory-Sign-Info')+sub[1]+sub[3])
pv2=decode(response(7));assert pv2[6]==b'\2';client=x25519.X25519PrivateKey.from_private_bytes(bytes(range(101,133)));shared=client.exchange(x25519.X25519PublicKey.from_public_bytes(pv2[3]));encrypt=hkdf(shared,b'Pair-Verify-Encrypt-Salt',b'Pair-Verify-Encrypt-Info');pvsub=decode(ChaCha20Poly1305(encrypt).decrypt(b'\0'*4+b'PV-Msg02',pv2[5],b''));assert pvsub[1]==v['identifier'];ed25519.Ed25519PublicKey.from_public_bytes(sub[3]).verify(pvsub[10],pv2[3]+pvsub[1]+public(client))
assert response(8)==b'\6\1\4';record=wire[offset:];assert len(record)==int.from_bytes(record[:2],'little')+18;write=hkdf(shared,b'Control-Salt',b'Control-Read-Encryption-Key');plain=ChaCha20Poly1305(write).decrypt(b'\0'*12,record[2:],record[:2]);head,body=plain.split(b'\r\n\r\n',1);assert head.startswith(b'RTSP/1.0 200 OK\r\n') and b'CSeq: 9\r\n' in head+b'\r\n' and plistlib.loads(body)==PROFILE
for flag in ['RTSPEnrollmentIntegrated','TCPAdapterEnrollmentIntegrated','durableEnrollmentBeforeM6','fullM6ResponseBoundaryVerified','enrollmentThenPairVerifyThenEncryptedInfo','defaultEnrollmentDisabled']:assert proof[flag]
assert not proof['nativeUSBEnrollmentTested'] and not proof['physicalPhoneTested']
for verifier in ['verify-pair-setup.py']+([] if arm_only else ['verify-channel-owner.py']):subprocess.run([sys.executable,str(HERE/verifier)],check=True,stdout=subprocess.DEVNULL)
report=dict(passed=True,producerSHA256=sha(Path(__file__)),ARMProofSHA256=sha(OUT/'validation.json'),setupCheckpointSHA256=sha(HERE/'build/pair-setup-tests/checkpoint.json'),USBRegressionCheckpointSHA256=None if arm_only else sha(HERE/'build/channel-owner-tests/checkpoint.json'),ARMGroups=11,referenceResponseComparisons=13,independentCapturedWireBytes=1637,capturedWireSHA256=sha(OUT/'wire.bin'),RTSPEnrollmentIntegrated=True,TCPAdapterEnrollmentIntegrated=True,enrollmentThenPairVerifyThenEncryptedInfo=True,fullM6SendQueueBoundaryVerified=True,defaultEnrollmentDisabled=True,contextBytes=proof['contextBytes'],ARMOnly=arm_only,nativeUSBControlRegressionPassed=not arm_only,nativeUSBEnrollmentTested=False,normalAppIntegrated=False,physicalPhoneTested=False)
(OUT/('checkpoint-arm.json' if arm_only else 'checkpoint.json')).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

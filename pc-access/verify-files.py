"""Check current native filesystem evidence, not PC transport acceptance."""
from pathlib import Path
import hashlib,json,struct
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;proof=HERE/'build/native-files-validation.json'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
j=json.loads(proof.read_text());assert j['passed']
for name,digest in j['sourceSHA256'].items():assert sha(ROOT/name)==digest,'Stale evidence: '+name
faults=HERE/'build/faults/validation.json';f=json.loads(faults.read_text());assert f['passed'] and f['compiledARM'] and f['groups']==14
for name,digest in f['sourceSHA256'].items():assert sha(ROOT/name)==digest,'Stale fault evidence: '+name
share=Path(j['run'])/'share';values=list(struct.unpack('<32I',(share/'pc-files-info.bin').read_bytes()))
assert values==j['results'] and values[:2]==[0x50465a41,1] and values[2:18]==[1]*16 and values[18]==131333 and not any(values[19:])
assert (share/'pc-資料.bin').read_bytes()==(share/'pc-input.bin').read_bytes()==bytes((i*37+11)&255 for i in range(131333))
assert not list(share.glob('*.azpc-*.tmp')) and not (share/'cancelled.bin').exists() and not (share/'short.bin').exists() and not (share/'wrong-token.bin').exists()
assert j['stableBytesVerified'] and j['realCEFiles'] and j['independentPCBytesMatched'] and j['originalROMImportsVerified'] and not j['postDispatchExceptions']
boot=j['boot'];assert boot['stoppedOnPrivateCompletion'] and not boot['fatalReported'] and not boot['stoppedOnPrivateException']
assert boot['romSha256']==boot['originalROMSha256']==sha(ROOT/'analysis/firmware/original-os.nb0')
for flag in ['physicalUSBConnectionTested','PCTransportImplemented','desktopStreamingImplemented']:assert not j[flag]
report=dict(passed=True,producerSHA256=sha(Path(__file__)),nativeProofSHA256=sha(proof),ARMFaultProofSHA256=sha(faults),nativeRun=j['run'],realCEFilesystemBackendTested=True,byteForByteTransferVerified=131333,temporaryUploadsRetired=True,originalROMUnchanged=True,PCTransportImplemented=False,desktopStreamingImplemented=False,physicalUSBConnectionTested=False)
(HERE/'build/checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

"""Strict owner gate: retain original DMA leak and require fixed three-read proof."""
from pathlib import Path
import hashlib,json,struct
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;BUILD=HERE/'build/owner-tests'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
fix=HERE/'build/hcd-abort-fix'
paths=[BUILD/'arm-validation.json',BUILD/'native-validation.json',BUILD/'native-stock-validation.json',BUILD/'native-dma-fix-validation.json',fix/'arm-validation.json',fix/'build.json'];arm,native,stock,fixed,hcd,hcd_build=[json.loads(p.read_text()) for p in paths]
for proof in [arm,native,stock,fixed,hcd,hcd_build]:
 for name,digest in proof['sourceSHA256'].items():assert sha(ROOT/name)==digest,'Stale evidence: '+name
assert arm['passed'] and arm['compiledARM'] and arm['invariants']==14 and arm['resultMask']==16383
assert stock['passed'] and stock['stockGuardRefusal'] and not stock['productionOwnerNativeTested'] and stock['results'][5:13]==[0]*8
assert hcd['passed'] and hcd['originalARMExecuted'] and hcd['candidateARMExecuted'] and hcd['actualDeletingDestructorChainExecuted'] and hcd['matrixCases']==180 and hcd['cyclesPerCase']==3
assert hcd['candidateDMALeaks']==hcd['doubleFrees']==hcd['freedStorageReads']==0
for p in [native,stock,fixed]:
 assert p['stableBytesVerified'] and not p['postDispatchExceptions'] and p['boot']['stoppedOnPrivateCompletion'] and not p['boot']['fatalReported']
 assert not p['normalAppIntegrated'] and not p['receiverProtocolInThisProof'] and not p['physicalPhoneTested'] and not p['nativeCarPlaySessionEstablished']
 fixture=Path(p['run'])
 for name,values in [('owner-info.bin',p['results']),('owner-final.bin',p['final'])]:
  path=fixture/'share'/name
  if path.exists():assert list(struct.unpack('<32I',path.read_bytes()))==values
 for epoch in range(1,4):
  for kind,field in [('ready','ready'),('removed','removed')]:
   path=fixture/'share'/f'owner-{kind}-{epoch}.bin'
   if path.exists():assert list(struct.unpack('<32I',path.read_bytes()))==p[field][epoch-1]
  path=fixture/'share'/f'owner-pool-before-{epoch}.bin'
  if path.exists():assert list(struct.unpack('<32I',path.read_bytes()))==p['poolBefore'][epoch-1]
 lines=(fixture/'boot.log').read_text(errors='replace').splitlines();start=next(i for i,s in enumerate(lines) if 'Azera legacy autorun queued entry=0' in s)
 assert not any("Exception '" in s for s in lines[start:])
reads=0;cleaned=0
for epoch,(ready,removed) in enumerate(zip(native['ready'],native['removed']),1):
 assert ready[:3]==[0x524f5a41,1,epoch] and removed[:3]==[0x444f5a41,1,epoch]
 if ready[3:10]==[1]*7 and removed[3]==6 and removed[4]==0:reads+=1
 if removed[5:16]==[1]*11 and removed[16]==0:cleaned+=1
assert not native['passed'] and reads==2 and cleaned==3 and native['ready'][2][3]==0 and native['ready'][2][10]==0
assert [p[4] for p in native['poolBefore']]==[94208,61440,28672] and [p[7] for p in native['poolBefore']]==[0,32768,65536]
assert fixed['passed'] and fixed['dmaAbortFix'] and fixed['boot']['romSha256']==hcd_build['privateROM_SHA256']
assert native['boot']['romSha256']==hcd_build['baseROM_SHA256']
usbd=json.loads((HERE/'build/usbd-detach-fix/build.json').read_text());assert stock['boot']['romSha256']==usbd['baseROM_SHA256']
for p in [native,stock,fixed]:assert p['boot']['originalROMSha256']==usbd['originalROM_SHA256']
for epoch,(ready,removed,pool) in enumerate(zip(fixed['ready'],fixed['removed'],fixed['poolBefore']),1):
 assert ready[:3]==[0x524f5a41,1,epoch] and ready[3:10]==[1]*7
 assert removed[:5]==[0x444f5a41,1,epoch,6,0] and removed[5:16]==[1]*11 and removed[16]==0 and removed[17]==6
 assert pool[:3]==[0x4d505a41,1,epoch] and pool[4:10]==[94208,94208,1,0,0,0]
assert fixed['final'][:11]==[0x464f5a41,1,3,1,1,1,1,94208,94208,0,0]
base=(HERE/'build/usbd-detach-fix/emulator-only-detach-fix.nb0').read_bytes();candidate=(fix/'emulator-only-abort-fix.nb0').read_bytes();offset=hcd_build['romOffset'];before=bytes.fromhex(hcd_build['beforeHex']);after=bytes.fromhex(hcd_build['afterHex'])
assert len(base)==len(candidate) and len(before)==len(after)==76 and base[offset:offset+76]==before and candidate[offset:offset+76]==after
assert base[:offset]==candidate[:offset] and base[offset+76:]==candidate[offset+76:]
assert sha(fix/'musbhcd-abort-candidate.dll')==hcd_build['candidateSHA256'] and sha(fix/'emulator-only-abort-fix.nb0')==hcd_build['privateROM_SHA256']
tools=ROOT/'analysis/emulator-tools';host=json.loads((tools/'carplay-host/build-validation.json').read_text())
for name,path in {'normal':'cerf-source/build/Release/Win32/cerf.exe','microphone':'microphone-host/cerf.exe','radio':'radio-host/cerf.exe','brightness':'brightness-host/cerf.exe','vehicle':'vehicle-host/cerf.exe'}.items():assert sha(tools/path)==host['otherHostSHA256'][name]
report=dict(passed=True,producerSHA256=sha(Path(__file__)),proofSHA256={str(p.relative_to(HERE)):sha(p) for p in paths},ownerImplemented=True,armFaultGroups=14,hcdAbortMatrixCases=180,stockStackRefusedNative=True,originalDMADepletionReproduced=True,originalThirdReadRefused=True,pendingReadCyclesVerified=3,nativeCleanupCyclesVerified=3,nativeDMAPoolRecoveredAfterEveryUnplug=True,finalModuleUnloadAndMutexDisposalVerified=True,nativeReconnectRun=fixed['run'],privateROM_SHA256=hcd_build['privateROM_SHA256'],threeCycleReconnectAccepted=True,normalHostsUnchanged=True,fullReceiverIntegrated=False,normalAppIntegrated=False,physicalPhoneTested=False,nativeCarPlaySessionEstablished=False,installed=False)
(BUILD/'checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

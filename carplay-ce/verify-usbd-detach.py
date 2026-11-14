"""Check byte guards and actual ARM/native unplug evidence; no session claim."""
from pathlib import Path
import hashlib,json,struct
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;BUILD=HERE/'build/usbd-detach-fix';TOOLS=ROOT/'analysis/emulator-tools'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
meta=json.loads((BUILD/'build.json').read_text());assert meta['built'] and not meta['installed']
assert sha(HERE/'build-usbd-detach-fix.py')==meta['producerSHA256']
assert sha(ROOT/'analysis/firmware/os-extracted/fs/Windows/usbd.dll')==meta['originalSHA256']
assert sha(ROOT/'analysis/firmware/original-os.nb0')==meta['originalROM_SHA256']
assert sha(BUILD/'usbd-detach-candidate.dll')==meta['candidateSHA256']
base=HERE/'build/hcd-short-fix/emulator-only-short-fix.nb0';candidate=BUILD/'emulator-only-detach-fix.nb0'
assert sha(base)==meta['baseROM_SHA256'] and sha(candidate)==meta['privateROM_SHA256']
a=base.read_bytes();b=candidate.read_bytes();offset=meta['romOffset'];before=bytes.fromhex(meta['beforeHex']);after=bytes.fromhex(meta['afterHex'])
assert len(a)==len(b) and len(before)==len(after)==52
assert a[offset:offset+52]==before and b[offset:offset+52]==after and a[:offset]==b[:offset] and a[offset+52:]==b[offset+52:]
proofs={}
def load(name):
 p=BUILD/name;proof=json.loads(p.read_text());assert proof['passed'];proofs[name]=sha(p)
 for path,digest in proof['sourceSHA256'].items():assert sha(ROOT/path)==digest,'Stale proof: '+path
 return proof
arm=load('arm-validation.json');assert arm['originalARMExecuted'] and arm['candidateARMExecuted'] and arm['lifecycleCases']==128 and arm['closePipeFalseRetirementCases']==18 and arm['nullDeviceCases']==2 and arm['freedStorageReads']==0
assert arm['stockTransferRetiredBeforeNotify'] and arm['candidateNotifyBeforeTransferRetirement'] and arm['moduleUnloadAfterCallbackVerified']
adapter=load('adapter-arm-validation.json');assert adapter['compiledARM'] and len(adapter['cases'])==6 and adapter['USBAndOSAreExplicitFixtures']
runs=[];polls=0
for name,early,polling,production_io in [('native-original-validation.json',False,False,False),('native-early-validation.json',True,False,False),('native-polling-validation.json',True,True,False),('native-adapter-validation.json',True,False,True)]:
 p=load(name);assert p['earlyNotify']==early and p['concurrentPolling']==polling and p['pendingTransferAtUnplug']
 assert p['productionIOAdapter']==production_io
 assert p['stableBytesVerified'] and not p['postDispatchExceptions'] and p['originalROMImportsVerified']
 assert not p['productionReceiverOwnerTested'] and not p['physicalUnplugTested'] and not p['nativeCarPlaySessionEstablished']
 assert p['boot']['stoppedOnPrivateCompletion'] and not p['boot']['fatalReported']
 assert p['boot']['romSha256']==(meta['privateROM_SHA256'] if early else meta['baseROM_SHA256']) and p['boot']['originalROMSha256']==meta['originalROM_SHA256']
 fixture=Path(p['run']);runs.append(p['run'])
 for file,field in [('detach-info.bin','results'),('detach-ready.bin','ready'),('detach-observed.bin','observed')]:assert list(struct.unpack('<32I',(fixture/'share'/file).read_bytes()))==p[field]
 v=p['observed'];assert all(v[i]==1 for i in [9,21,22,24,30]) and all(p['results'][i]==1 for i in range(2,10)) and all(p['ready'][i]==1 for i in range(2,9))
 if early:
  assert v[10:13]==[0x70695053,0x6e725453,1] and all(v[i]==1 for i in [15,16,18,25,27]) and v[28:30]==[0xdeaddead,0xdeaddead]
 else:assert v[10]==0xdeaddead and all(v[i]==0 for i in [11,12,18,19,20,25,27,28,29])
 assert (v[26]>0) if polling else v[26]==0
 if polling:polls=v[26]
 if production_io:assert v[17]==v[23]==6 and v[19:21]==[1,1] and v[31]==1
 lines=(fixture/'boot.log').read_text(errors='replace').splitlines();start=next(i for i,s in enumerate(lines) if 'Azera legacy autorun queued entry=0' in s)
 assert not any("Exception '" in s for s in lines[start:])
host=json.loads((TOOLS/'carplay-host/build-validation.json').read_text());assert sha(TOOLS/'carplay-host/cerf.exe')==host['privateHostSHA256']
others={'normal':'cerf-source/build/Release/Win32/cerf.exe','microphone':'microphone-host/cerf.exe','radio':'radio-host/cerf.exe','brightness':'brightness-host/cerf.exe','vehicle':'vehicle-host/cerf.exe'}
assert all(sha(TOOLS/path)==host['otherHostSHA256'][name] for name,path in others.items())
report=dict(passed=True,producerSHA256=sha(Path(__file__)),proofSHA256=proofs,nativeRuns=runs,lifecycleCases=128,falseCloseRetirementCases=18,nullDeviceCases=2,concurrentNativePolls=polls,adapterFaultGroups=6,productionIOQuiescenceNativeVerified=True,guardedCallbackRetirementNativeVerified=True,earlyNotificationBeforeUSBDRetirementVerified=True,workerJoinBeforeClientCleanupVerified=True,normalHostsUnchanged=True,originalROMUnchanged=True,privateROM_SHA256=meta['privateROM_SHA256'],productionReceiverOwnerImplemented=False,fullCarPlaySessionEstablished=False,physicalUnplugTested=False,installed=False)
(BUILD/'checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

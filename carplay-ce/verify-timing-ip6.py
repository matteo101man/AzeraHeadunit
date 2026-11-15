"""Verify native UDP traffic, lifetime evidence and current ARM fault coverage."""
from pathlib import Path
import hashlib,json,struct,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
arm_path=HERE/'build/timing-ip6-tests/validation.json';arm=json.loads(arm_path.read_text());assert arm['passed'] and arm['compiledARM'] and arm['groups']==10 and arm['contextBytes']==1736
for n,h in arm['sourceSHA256'].items():assert sha(ROOT/n)==h,n
assert sha(arm_path.parent/'harness.elf')==arm['armSHA256']
path=HERE/'build/timing-ip6-native-tests/native-validation.json';proof=json.loads(path.read_text());assert proof['passed'] and proof['stableBytesVerified'] and not proof['postDispatchExceptions'] and proof['originalROMImportsVerified']
for n,h in proof['sourceSHA256'].items():assert sha(ROOT/n)==h,n
share=Path(proof['run'])/'share';raw=lambda n:list(struct.unpack('<32I',(share/n).read_bytes()))
v=raw('timing-ip6-info.bin');assert v==proof['results'] and v[:8]==[0x55545a41,1,1,1,2,2,2,2]
assert v[8]==16 and v[9]==v[12]+4 and v[10:12]==[6,6] and v[12]>=6 and v[13:17]==[4,2,2,2] and v[17:21]==[1736,1,1,1] and v[25]==16 and v[26]==0 and v[27]>0 and not any(v[28:])
linux=json.loads((share/'linux-timing-result.json').read_text());assert linux==proof['linux'] and linux['error'] is None and not linux['clientErrors'] and linux['threadClosed']
assert linux['epochs']==2 and linux['requestsAnswered']==6 and linux['answersReceived']==4 and linux['invalidSent']==6 and linux['framesToLinux']==v[21] and linux['framesToCE']==v[22] and [i['ifname'] for i in linux['interfacesAfterStop']]==['lo']
wire=json.loads((share/'timing-wire.json').read_text());assert len(wire)==16+v[9]
def unpack(p):
 assert len(p)==32 and p[:1]==b'\x80' and p[1] in [210,211] and p[2:8]==b'\0\7'+bytes(4)
 return struct.unpack('>BBHIQQQ',p)
for epoch in [1,2]:
 r=raw(f'timing-epoch-{epoch:08x}.bin');assert r==proof['epochs'][epoch-1] and r[:4]==[0x55545a41,1,epoch,8] and r[4]==r[7]+2 and r[5:7]==[3,3] and r[7]>=3 and r[8:14]==[2,1,int(epoch==2),1,1,1736] and not any(r[14:])
 for prefix in ['timing-ready','timing-committed','timing-port-rejected','timing-peer-rejected','timing-malformed-rejected','timing-peer-done','timing-retired']:
  assert (share/f'{prefix}-{epoch:08x}.bin').read_bytes()==struct.pack('<3I',0x55545a41,1,epoch)
 entries=[e for e in wire if e['epoch']==epoch];incoming=[e for e in entries if e['direction']=='toCE'];outgoing=[e for e in entries if e['direction']=='fromCE'];assert len(incoming)==8 and len(outgoing)==r[4]
 bad=[e for e in incoming if e['label'] in ['wrongPort','wrongPeer','malformed']];assert len(bad)==3
 assert [(e['source'],e['port'],e['label']) for e in bad]==[('fe80::1',45403,'wrongPort'),('fe80::2',45402,'wrongPeer'),('fe80::1',45402,'malformed')]
 origins={};queries={};asked={}
 for e in incoming:
  p=bytes.fromhex(e['hex'])
  if e['label']=='malformed':assert p==b'bad timing';continue
  _,kind,_,_,t1,t2,t3=unpack(p)
  if e['label'] in ['beforeCommit','validRequest']:
   assert e['source']=='fe80::1' and e['port']==45402 and kind==210 and t1==t2==0
   assert t3==({'beforeCommit':0x11110000,'validRequest':0x22220000}[e['label']]+epoch);origins[t3]=0
  elif e['label']=='matchedResponse':
   assert kind==211 and t2==t3==(t1+5*(1<<32)+(1<<32)//50)&((1<<64)-1);assert t1 not in queries;queries[t1]=0
 for e in outgoing:
  assert e['source']=='fe80::a0:b0ff:fec0:d0e0' and e['port']==45401
  _,kind,_,_,t1,t2,t3=unpack(bytes.fromhex(e['hex']))
  if kind==210:
   assert not t1 and not t2 and t3 not in asked;asked[t3]=1
   if t3 in queries:queries[t3]+=1
  else:assert t1 in origins and t2==t3 and t2>0;origins[t1]+=1
 assert len(asked)==r[7] and set(queries)<=set(asked) and len(queries)==3 and all(n==1 for n in queries.values()) and len(origins)==2 and all(n==1 for n in origins.values())
boot=proof['boot'];assert boot['stoppedOnPrivateCompletion'] and not boot['fatalReported'] and boot['privateROMImage'] is None
assert boot['romSha256']==boot['originalROMSha256']==sha(ROOT/'analysis/firmware/original-os.nb0')=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
for k in ['nativeTimingUDPTested','peerAddressAndPortFilteringTested','uncommittedTrafficBlocked','nativeTransmitBackpressureTested','unsentRequestRetired','samePortReopenTested']:assert proof[k]
for k in ['OSClockChanged','USBTransportInThisProof','RTSPIntegrated','nativeCarPlaySessionEstablished','physicalPhoneTested']:assert not proof[k]
subprocess.run([sys.executable,str(HERE/'verify-timing.py')],check=True,stdout=subprocess.DEVNULL)
subprocess.run([sys.executable,str(HERE/'verify-ip6.py')],check=True,stdout=subprocess.DEVNULL)
report=dict(passed=True,producerSHA256=sha(Path(__file__)),ARMProofSHA256=sha(arm_path),nativeProofSHA256=sha(path),timingCoreCheckpointSHA256=sha(HERE/'build/timing-native-tests/checkpoint.json'),IPv6CheckpointSHA256=sha(HERE/'build/ip6-tests/checkpoint.json'),wireTranscriptSHA256=sha(share/'timing-wire.json'),ARMGroups=10,ownerContextBytes=1736,nativeUDPLifetimes=2,clockRepliesMatched=6,phoneRequestsAnswered=4,rejectedAddressPortMalformedDatagrams=6,uncommittedTrafficBlocked=True,realQueueBackpressureTested=True,unsentTimingRequestErased=True,samePortReopened=True,staleLeaseSafetyARMTested=True,originalROMUnchanged=True,USBTransportInThisProof=False,RTSPIntegrated=False,nativeCarPlaySessionEstablished=False,physicalPhoneTested=False,scope=proof['scope'])
(path.parent/'checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

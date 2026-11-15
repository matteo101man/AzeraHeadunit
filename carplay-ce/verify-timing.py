"""Recompute the independent clock conversations and verify native CE results."""
from pathlib import Path
import hashlib,json,struct,sys,tempfile
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;sys.path.insert(0,str(HERE/'tests'))
from timing_vectors import create
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
arm_path=HERE/'build/timing-tests/validation.json';arm=json.loads(arm_path.read_text())
assert arm['passed'] and arm['compiledARM'] and arm['groups']==9 and arm['commands']==2083 and arm['contextBytes']==144
for n,h in arm['sourceSHA256'].items():assert sha(ROOT/n)==h,n
assert sha(arm_path.parent/'harness.elf')==arm['armSHA256'] and sha(arm_path.parent/'actual.bin')==arm['actualSHA256']
path=HERE/'build/timing-native-tests/native-validation.json';proof=json.loads(path.read_text());assert proof['passed'] and proof['nativeClockExecuted'] and proof['originalROMImportsVerified'] and proof['stableBytesVerified'] and not proof['postDispatchExceptions']
for n,h in proof['sourceSHA256'].items():assert sha(ROOT/n)==h,n
share=Path(proof['run'])/'share';values=list(struct.unpack('<32I',(share/'timing-info.bin').read_bytes()))
assert values==proof['results'] and values[:11]==[0x4d545a41,1,1,2083,1,1,1,144,1,1,1] and not any(values[11:])
with tempfile.TemporaryDirectory(prefix='azera-timing-oracle-') as d:
 fresh=Path(d);meta=create(fresh);assert meta==proof['vectors']==arm['vectors']==json.loads((share/'timing-vectors.json').read_text())
 for name in ['timing-commands.bin','timing-expected.bin']:
  assert (share/name).read_bytes()==(fresh/name).read_bytes()==(arm_path.parent/name).read_bytes()
 actual=(share/'timing-actual.bin').read_bytes();assert actual==(fresh/'timing-expected.bin').read_bytes()==(arm_path.parent/'actual.bin').read_bytes()
assert len(actual)==2083*128 and sha(share/'timing-actual.bin')==proof['actualSHA256']==arm['actualSHA256']==meta['expectedSHA256']
assert actual[-128:][116:120]==struct.pack('<I',1)
boot=proof['boot'];assert boot['stoppedOnPrivateCompletion'] and not boot['fatalReported'] and boot['privateROMImage'] is None
assert boot['romSha256']==boot['originalROMSha256']==sha(ROOT/'analysis/firmware/original-os.nb0')=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
source=HERE/'tests/reference/timing-source.json';upstream=json.loads(source.read_text());assert upstream['upstream']=='https://github.com/f-io/LIVI'
for n,h in upstream['files'].items():assert sha(source.parent/n)==h,n
assert not any(proof[k] for k in ['OSClockChanged','UDPTransportTested','RTSPIntegrated','nativeCarPlaySessionEstablished','physicalPhoneTested'])
report=dict(passed=True,producerSHA256=sha(Path(__file__)),ARMProofSHA256=sha(arm_path),nativeProofSHA256=sha(path),upstreamCommit=upstream['commit'],upstreamSourceSHA256=upstream['files'],groups=9,nativeCommands=2083,contextBytes=144,independentOracleRecomputed=True,originalROMNativeResultsMatched=True,actualSHA256=proof['actualSHA256'],clockStepAndSlewTested=True,delayFilterTested=True,staleAndExpiredRepliesTested=True,NTP2036EraRolloverTested=True,monotonicRolloverTested=True,subMillisecondRoundingRetained=True,finalClockErasureVerified=True,OSClockChanged=False,UDPTransportTested=False,RTSPIntegrated=False,physicalPhoneTested=False,scope=proof['scope'])
(path.parent/'checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

"""Independent artifact, original ARM, private host and PCM packet verification."""
from pathlib import Path
import hashlib,json,struct,sys
ROOT=Path(__file__).resolve().parents[1];HERE=ROOT/'carplay-ce';BUILD=globals().get('NATIVE_AUDIO_PROOF_DIR',HERE/'build/audio-clock-native-tests');sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def checked(path):
 j=json.loads(path.read_text());assert j['passed'],path
 for n,h in j.get('sourceSHA256',{}).items():assert sha(ROOT/n)==h,n
 return j
proof_path=BUILD/'native-validation.json';proof=checked(proof_path);driver=checked(HERE/'build/audio-clock-tests/validation.json');model_path=HERE/'build/audio-clock-model-tests/validation.json';model=checked(model_path);host_path=globals().get('NATIVE_AUDIO_HOST_BUILD',HERE/'build/audio-clock-host/build-validation.json');host=checked(host_path);ghidra_path=HERE/'build/audio-clock-tests/ghidra-validation.json';ghidra=checked(ghidra_path)
assert driver['originalARMExecuted'] and driver['nominalPCMRate']==44100 and driver['physicalClockMeasured']==False
assert model['checks']==672 and model['unknownProfilesSelectNoOverride'] and model['nominalPCMRate']==44100
assert sha(model_path)==proof['clockModelARMProofSHA256'] and sha(host_path)==proof['clockHostBuildSHA256']
assert host['otherHostsUnchanged'] and host['originalGuestFirmwareModified']==False and host['syntheticCompletionAdded']==False
assert sha(Path(host['privateHost']))==host['privateHostSHA256']==proof['clockHostSHA256']
for n,h in host['generatedSHA256'].items():assert sha(Path(host['sourceRoot'])/n)==h,n
for n,h in host['otherHostSHA256'].items():assert sha(Path(n))==h,n
metadata=json.loads((ghidra_path.parent/'ghidra-metadata.json').read_text());assert sha(ghidra_path.parent/'ghidra-metadata.json')==ghidra['metadataSHA256'];assert metadata['driverSHA256']==driver['driverSHA256'] and metadata['readOnlyProject']
assert [(f['address'],f['label']) for f in metadata['functions']]==[('c08737b0','SetPlaybackPitchQ15'),('c0878ca0','ConfigureAudioSerialPort')]
assert proof['nativeCEWaveDriverTested'] and proof['nativeOutputDevice']==1 and proof['privateAudioClockModelUsed'] and proof['productionDeadlinesChanged']==False and proof['originalGuestFirmwareModified']==False
assert proof['boot']['stoppedOnPrivateCompletion'] and not proof['boot']['fatalReported'] and not proof['boot']['stoppedAfterDeadline']
rom=ROOT/'analysis/firmware/original-os.nb0';assert sha(rom)==proof['boot']['romSha256']==proof['boot']['originalROMSha256']=='3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c'
fixture=Path(proof['run']);share=fixture/'share';state=list(struct.unpack('<32I',(share/'audio-playback-state.bin').read_bytes()));assert state==proof['state'] and state[:6]==[0x41505a41,1,1,2,36,36] and state[6]>=24 and state[7]==2 and state[8]>0 and state[9:16]==[3,0,0,0,0,3,1] and not any(state[16:])
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
keys=(share/'audio-keys.bin').read_bytes();assert keys==bytes(range(64));sample_count=0;wire_hashes=[]
for index,rate,channels in [(0,16000,1),(1,44100,2),(2,48000,2)]:
 wire=(share/f'audio-packets-{index}.bin').read_bytes();size=640 if index==0 else 1408;assert len(wire)==12*(size+36)
 for ordinal in range(12):
  p=wire[ordinal*(size+36):(ordinal+1)*(size+36)];header=struct.unpack('>BBHII',p[:12]);assert header==(0x80,96,ordinal,ordinal*(320 if index==0 else 352),0) and int.from_bytes(p[-8:],'little')==ordinal
  pcm=ChaCha20Poly1305(keys[:32]).decrypt(bytes(4)+p[-8:],p[12:-8],p[4:12]);assert list(struct.unpack('>'+'h'*(size//2),pcm))==[((j+ordinal*7)%129)-64 for j in range(size//2)];sample_count+=size//2
 wire_hashes.append(sha(share/f'audio-packets-{index}.bin'))
source=(fixture/'exe/collector.c').read_text();assert 'rates[3]={16000,44100,48000}' in source and 'channels[3]={1,2,2}' in source and 'GetTickCount()-at>=250' in source and 'now-b->at)>=500' in source and 'now-c->warm_at)>=1500' in source
assert proof['clockTrace'] and all('nominal=44100' in line and 'SRGR1=00000F43 SRGR2=0000101F PCR=00000A02 XCR1=000000A0 XCR2=00000001' in line for line in proof['clockTrace'])
half_path=HERE/'build/audio-dma-half-tests/validation.json';half=checked(half_path);assert half['originalARMExecuted'] and half['halfBytes']==8320 and half['halfInterruptBit']==4 and half['frameInterruptBit']==8
playback=checked(HERE/'build/audio-playback-tests/validation.json');packets=checked(HERE/'build/audio-stream-tests/validation.json');assert playback['groups']==6 and packets['groups']==9 and playback['startupWarmupMS']==1500 and playback['callbackWatchdogMS']==500 and packets['plaintextFreshnessMS']==250
assert sha(HERE/'build/audio-playback-tests/harness.elf')==playback['ARM_SHA256'] and sha(HERE/'build/audio-stream-tests/harness.elf')==packets['ARM_SHA256']
report=dict(passed=True,nativeProofSHA256=sha(proof_path),producerSHA256=sha(Path(__file__)),run=proof['run'],originalARMClockContractVerified=True,nominalPCMRate=44100,clockModelChecks=672,nativePCMFormats=[[16000,1],[44100,2],[48000,2]],encryptedPacketsVerified=36,signedSamplesVerified=sample_count,nativeDriverCompletions=state[6],normalDrainRounds=2,inFlightRevokeResetVerified=state[8]>0,allAppWaveHandlesAndHeadersRetired=True,otherHostsUnchanged=True,originalROMUnchanged=True,productionDeadlinesChanged=False,physicalClockMeasured=False,physicalPhoneTested=False,physicalCarTested=False,RTSPAudioNegotiated=False,audioFullFeatureComplete=False,dmaHalfContractVerified=True,postDriverPCMVerified=False,dmaHalfProofSHA256=sha(half_path),packetSHA256=wire_hashes,scope='Independent verification of original ARM rate/register evidence, strict private clock model, unchanged source/payload/freshness policy and original-ROM native wave delivery/cleanup. No physical speaker latency, UDP/RTSP audio session, codec advertisement or factory audio arbitration claim.')
(BUILD/'checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

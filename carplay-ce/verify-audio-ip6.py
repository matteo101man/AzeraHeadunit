"""Independent Ethernet/crypto/native-driver/DMA audit for the UDP checkpoint."""
from pathlib import Path
import ipaddress
HERE=Path(__file__).resolve().parent;base=HERE/'verify-audio-clock.py';source=base.read_text()
source=source[:source.index("keys=(share/'audio-keys.bin')")]
source=source.replace('build/audio-clock-native-tests','build/audio-ip6-native-tests').replace('build/audio-clock-host','build/audio-dma-host')
exec(compile(source,str(base),'exec'))
assert proof['productionIPv6StackUsed'] and proof['syntheticEthernetFixture'] and proof['freshPerFormatKeys']
assert proof['nativeDriverProbePassed'] and proof['postDriverDMACapturePassed'] and not proof['negativeControl'] and not proof['RTSPAudioNegotiated']
keys=(share/'audio-keys.bin').read_bytes();assert len(keys)==192 and len({keys[i*64:i*64+32] for i in range(3)})==3
assert all(keys[i*64:i*64+32]!=keys[i*64+32:i*64+64] for i in range(3))
def checksum(data):
 if len(data)&1:data+=b'\0'
 v=sum(struct.unpack('!'+str(len(data)//2)+'H',data))
 while v>>16:v=(v&65535)+(v>>16)
 return (~v)&65535
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
sample_count=0;wire_hashes=[]
for index,size in enumerate([640,1408,1408]):
 data=(share/f'audio-packets-{index}.bin').read_bytes();length=size+98;assert len(data)==12*length
 for ordinal in range(12):
  frame=data[ordinal*length:(ordinal+1)*length];assert frame[:14]==bytes.fromhex('02a0b0c0d0e002123456789a86dd')
  assert struct.unpack('!IHBB',frame[14:22])==(6<<28,size+44,17,64)
  assert frame[22:38]==ipaddress.IPv6Address('fe80::1').packed and frame[38:54]==ipaddress.IPv6Address('fe80::a0:b0ff:fec0:d0e0').packed
  udp=frame[54:];assert struct.unpack('!HHH',udp[:6])==(7001,45403,len(udp))
  assert checksum(frame[22:54]+struct.pack('!I3xB',len(udp),17)+udp)==0
  p=udp[8:];assert struct.unpack('>BBHII',p[:12])==(0x80,100,ordinal,ordinal*(320 if index==0 else 352),0)
  assert int.from_bytes(p[-8:],'little')==ordinal
  pcm=ChaCha20Poly1305(keys[index*64:index*64+32]).decrypt(bytes(4)+p[-8:],p[12:-8],p[4:12]);assert list(struct.unpack('>'+'h'*(size//2),pcm))==[((j+ordinal*7)%129)-64 for j in range(size//2)];sample_count+=size//2
 wire_hashes.append(sha(share/f'audio-packets-{index}.bin'))
sys.path.insert(0,str(HERE/'tests'))
from audio_dma_capture import verify
capture=verify(share/'audio-dma-capture.bin');capture_path=BUILD/'capture-validation.json'
assert capture['passed'] and capture==json.loads(capture_path.read_text())
assert sha(capture_path)==proof['captureProofSHA256'] and capture['captureSHA256']==proof['captureSHA256']
fault=checked(HERE/'build/audio-ip6-tests/validation.json');wire=checked(HERE/'build/audio-ip6-wire-tests/validation.json')
assert fault['groups']==11 and fault['UDPBoundaryMocked'] and wire['groups']==4 and wire['realLwIP'] and not wire['UDPBoundaryMocked']
for folder,report in [('audio-ip6-tests',fault),('audio-ip6-wire-tests',wire)]:assert sha(HERE/'build'/folder/'harness.elf')==report['ARM_SHA256']
for name,key in [('downlink-ethernet.bin','downlinkSHA256'),('uplink-ethernet.bin','uplinkSHA256')]:assert sha(HERE/'build/audio-ip6-wire-tests'/name)==wire[key]
collector=(fixture/'exe/collector.c').read_text();entry=collector[collector.index('void CollectorEntry(void)'):]
assert 'cp_ip6_input(wire,n+98)||cp_audio_ip6_step(&network_audio,GetTickCount())||cp_audio_ip6_output(' in entry
assert 'rates[3]={16000,44100,48000}' in entry and 'channels[3]={1,2,2}' in entry
assert 'GetTickCount()-at>=250' in entry and 'now-b->at)>=500' in collector and 'now-c->warm_at)>=1500' in collector
assert 'cp_audio_receive(' not in entry and 'cp_audio_ip6_consume(' in entry and 'cp_audio_ip6_stop(' in entry and 'cp_ip6_stop()' in entry
report=dict(passed=True,producerSHA256=sha(Path(__file__)),nativeProofSHA256=sha(BUILD/'native-validation.json'),originalROMUnchanged=True,otherHostsUnchanged=True,realLwIP=True,encryptedEthernetPacketsVerified=36,signedSamplesVerified=sample_count,nativeDriverCompletions=state[6],dmaReads=capture['dmaReads'],nativeRenders=capture['nativeRenders'],dmaCaptureSHA256=capture['captureSHA256'],postDriverMemoryHandoffVerified=True,faultInjectionGroups=11,actualNetworkGroups=4,productionDeadlinesChanged=False,freshPerFormatKeys=True,RTSPAudioNegotiated=False,physicalPhoneTested=False,physicalCarTested=False,audioFullFeatureComplete=False,packetSHA256=wire_hashes,scope='Independent audit of actual ARM lwIP, encrypted Ethernet PCM, native CE waveOut cleanup and every captured original-renderer/DMA buffer. Local fixture peer and explicit SETUP/RECORD/input-output policy remain test inputs. No negotiated phone session, jitter scheduler, RTCP recovery, native microphone capture, MFi or physical speaker proof.')
(BUILD/'checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

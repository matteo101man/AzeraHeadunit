"""Original-ROM network-to-waveOut path on the verified DMA emulator."""
from pathlib import Path
layer=Path(__file__).with_name('run_audio_dma_native.py');text=layer.read_text()
exec(compile(text[:text.rindex('exec(compile(source')],str(layer),'exec'))
assert not control,'Negative IRQ control belongs to the separate DMA checkpoint'
source=source.replace('audio-dma-native-tests','audio-ip6-native-tests').replace("('audio-dma-native-'+str(time.time_ns()))","('audio-ip6-native-'+str(time.time_ns()))").replace("tag='carplay-audio-dma'","tag='carplay-audio-ip6'").replace('azera-carplay-audio-dma-console.txt','azera-carplay-audio-ip6-console.txt').replace("native_host.prepare(boot,'audio-dma-native-host')","native_host.prepare(boot,'audio-ip6-native-host')")
source=source.replace("expand(HERE/'tests/ce-audio-playback-native.c')","expand(HERE/'tests/ce-audio-ip6-native.c')")
source=source.replace("pin(HERE/'tests/audio_dma_capture.py')","pin(HERE/'tests/audio_dma_capture.py');pin(HERE/'tests/run_audio_dma_native.py')")
anchor="fixture=ROOT/'analysis/prototypes/usb-startup'";assert source.count(anchor)==1
setup="""network_path=HERE/'build/ip6/build.json';network=json.loads(network_path.read_text());assert network['passed'];network_archive=Path(network['archive']);assert sha(network_archive)==network['archiveSHA256'];pin(network_path);pin(network_archive)
for n,h in network['sourceSHA256'].items():assert sha(ROOT/n)==h,n;pins[n]=h
for name in ['audio-ip6-tests','audio-ip6-wire-tests']:
 p=HERE/'build'/name/'validation.json';j=json.loads(p.read_text());assert j['passed'];pin(p)
 for n,h in j['sourceSHA256'].items():assert sha(ROOT/n)==h,n;pins[n]=h
"""
source=source.replace(anchor,setup+anchor)
source=source.replace('keys=bytes(range(64))','keys=bytes((j+index*67)&255 for index in range(3) for j in range(64))')
source=source.replace("h=struct.pack('>BBHII',0x80,96,i,","h=struct.pack('>BBHII',0x80,100,i,")
source=source.replace('ChaCha20Poly1305(keys[:32])','ChaCha20Poly1305(keys[index*64:index*64+32])')
# Produce independently checksummed complete Ethernet/IPv6/UDP fixtures.
anchor="p=share/f'audio-packets-{index}.bin';p.write_bytes(b''.join(parts));pin(p)";assert source.count(anchor)==1
fixture="""import ipaddress
 own=ipaddress.IPv6Address('fe80::a0:b0ff:fec0:d0e0').packed;peer=ipaddress.IPv6Address('fe80::1').packed
 def checksum(data):
  if len(data)&1:data+=b'\\0'
  value=sum(struct.unpack('!'+str(len(data)//2)+'H',data))
  while value>>16:value=(value&65535)+(value>>16)
  return (~value)&65535
 frames=[]
 for packet in parts:
  udp=struct.pack('!HHHH',7001,45403,len(packet)+8,0)+packet
  check=checksum(peer+own+struct.pack('!I3xB',len(udp),17)+udp) or 65535
  udp=udp[:6]+struct.pack('!H',check)+udp[8:]
  frames.append(bytes.fromhex('02a0b0c0d0e002123456789a86dd')+struct.pack('!IHBB',6<<28,len(udp),17,64)+peer+own+udp)
 p=share/f'audio-packets-{index}.bin';p.write_bytes(b''.join(frames));pin(p)"""
source=source.replace(anchor,fixture)
source=source.replace("repr(str(archive))+\",'-target'\"","repr(str(archive))+','+repr(str(network_archive))+\",'-target'\"")
anchor="(BUILD/'native-validation.json').write_text";assert source.count(anchor)==1
source=source.replace(anchor,"report.update(productionIPv6StackUsed=True,syntheticEthernetFixture=True,freshPerFormatKeys=True,RTSPAudioNegotiated=False,scope=report['scope']+' Actual lwIP IPv6/UDP and the production audio UDP owner precede native waveOut. Independently checksummed local Ethernet fixtures supply 36 packets; fresh per-format keys and explicit local commit/RECORD are test inputs, not a negotiated RTSP session.')\n"+anchor)
exec(compile(source,str(Path(__file__)),'exec'))

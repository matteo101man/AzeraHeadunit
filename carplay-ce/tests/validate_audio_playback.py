"""Actual ARM RTP -> PCM -> CE wave adapter, including driver failure ownership."""
from pathlib import Path
base=Path(__file__).with_name('validate_audio_stream.py');text=base.read_text().split('cases=[];rng',1)[0]
text=text.replace("OUT=HERE/'build/audio-stream-tests'","OUT=HERE/'build/audio-playback-tests'").replace("HERE/'tests/audio-stream-arm.c'","HERE/'audio-playback.c',HERE/'ce-audio-playback.c',HERE/'tests/audio-playback-arm.c'")
exec(compile(text,str(base),'exec'))
for p in [base,HERE/'audio-playback.h',HERE/'tests/audio-stream-arm.c']:pins[str(p.relative_to(ROOT))]=sha(p)
def play(op):
 u.reg_write(UC_ARM_REG_R0,op);u.reg_write(UC_ARM_REG_SP,0x40ff000);u.reg_write(UC_ARM_REG_LR,0x300000);u.emu_start(sym['Play'],0x300000,count=10000000);assert u.reg_read(UC_ARM_REG_PC)==0x300000,op;return u.reg_read(UC_ARM_REG_R0)
def pm():play(5);return list(struct.unpack('<32I',raw('playmeta',128)))
def start(rate=44100,channels=2):
 put('fail',0);assert play(4)==0;put('lease',1);put('epoch',71);put('now',1000);put('rate',rate);put('channels',channels);put('nohandle',0);put('synchronous',0);put('counts',bytes(24));put('play_bytes',1408);assert play(0)==0;assert play(2)==1
 for i in range(4):put('index',i);play(3)
 assert play(2)==0 and pm()[7]==0;put('counts',bytes(24))
cases=[]
for rate in [16000,22050,24000,44100,48000]:
 for channels in [1,2]:
  start(rate,channels);f=raw('format',18);assert struct.unpack('<HHIIHHH',f)==(1,channels,rate,rate*channels*2,channels*2,16,0);assert pm()[5:7]==[0,1] and play(4)==0 and play(9)==1
cases.append('ten supported exact mono/stereo formats use CE device 1, 32-byte headers and CALLBACK_FUNCTION ABI; close erases the entire owner')
start();begin();samples=[(i*73%65536)-32768 for i in range(704)];pcm=struct.pack('<704h',*samples);wire_pcm=struct.pack('>704h',*samples)
assert receive(packet(wire_pcm))==0 and play(8)==0;state=pm();assert state[8:12]==[3,0,0,0] and bytes(u.mem_read(state[16],1408))==pcm and raw('plain',8192)==bytes(8192)
put('play_pcm',bytes(1408));assert bytes(u.mem_read(state[16],1408))==pcm;assert play(6)==0 and pm()[12:16]==[0]*4;put('index',0);play(3);assert play(2)==0 and pm()[8:12]==[0]*4 and bytes(u.mem_read(state[16],8192))==bytes(8192)
cases.append('authenticated big-endian stereo RTP reaches private native PCM copies sample-for-sample; callbacks only flag the matching header and poll releases it')
start();put('play_input',pcm)
for _ in range(4):assert play(1)==0
counts=raw('counts',24);assert play(1)==1 and raw('counts',24)==counts
put('epoch',72);assert play(1)==3;put('epoch',71);put('lease',2);assert play(1)==3 and pm()[1]==1;assert play(4)==0 and play(9)==1
cases.append('four buffers apply backpressure without extra driver writes; wrong epochs and revoked audio leases cannot submit, and stop retires queued work')
for stage in [1,2,3,4,5,6]:
 start();put('fail',stage)
 if stage==1:
  assert play(4)==0;assert play(0)==7
 elif stage in [2,3]:assert play(1)==7
 elif stage==4:assert play(1)==0;put('index',0);play(3);assert play(2)==7
 else:assert play(1)==0;assert play(4)==1
 assert pm()[0]==1 and pm()[1]==1 and pm()[2]==88 and pm()[4]==9
 before=raw('counts',24);assert play(1)==7 and raw('counts',24)==before
 put('fail',0);assert play(4)==0 and play(9)==1
start();play(4);put('nohandle',1);assert play(0)==7 and pm()[2]==0 and play(4)==0
cases.append('open, prepare, write, unprepare, reset and close failures retain handles/storage and the original native error until explicit cleanup succeeds')
start();put('synchronous',1);assert play(1)==0 and pm()[12]==1 and play(2)==0 and pm()[8]==0
start();assert play(1)==0;put('now',1499);assert play(2)==0;put('now',1500);assert play(2)==5 and pm()[1]==1;assert play(4)==0
cases.append('synchronous driver completion is safe; missing callbacks stop new writes at 500ms and retain all resources until reset/close')
start();before=raw('counts',24)
for n in [0,1,3,8193]:put('play_bytes',n);assert play(1)==2 and raw('counts',24)==before
start(16000,1);put('play_bytes',1602);assert play(1)==2;assert play(4)==0
for rate,channels in [(0,1),(22000,1),(96000,2),(48000,0),(48000,3)]:put('rate',rate);put('channels',channels);assert play(0)==2
cases.append('unsupported rates, channel counts, partial frames and packets over 50ms reject without opening or writing the device')
start();play(4);put('synchronous',0);assert play(0)==0;put('play_input',pcm);assert play(1)==1 and pm()[7]==2
m=pm();assert all(bytes(u.mem_read(m[16+i],1764))==bytes(1764) for i in range(4));put('now',2499);assert play(2)==1;put('now',2500);assert play(2)==5 and pm()[1]==1;assert play(4)==0
report=dict(passed=True,compiledARM=True,groups=len(cases),checks=cases,contextBytes=play(7),slots=4,maxPacketMS=50,callbackWatchdogMS=500,startupWarmupMS=1500,encryptedPCMToWaveAdapter=True,sourceSHA256=pins,ARM_SHA256=sha(OUT/'harness.elf'),producerSHA256=sha(Path(__file__)),nativeCETested=False,physicalPhoneTested=False,factoryAudioAuthorityImplemented=False,scope='Production ARM RTP cryptography and PCM conversion connected to the production CE playback owner and actual CE adapter entrypoints. Wave APIs/callbacks are mocked, and the audio-output lease is synthetic. No RTSP negotiation, sockets, compressed decoder, factory source grant or audible hardware in this proof.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))

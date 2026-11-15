"""Actual ARM DSP -> authenticated RTP uplink, independently decrypted on PC."""
from pathlib import Path
parent=Path(__file__).with_name('validate_audio_stream.py');source=parent.read_text().split('def meta():',1)[0]
source=source.replace("OUT=HERE/'build/audio-stream-tests'","OUT=HERE/'build/microphone-uplink-tests'")
source=source.replace("sources=[HERE/'audio-stream.c',HERE/'tests/audio-stream-arm.c']","sources=[HERE/'audio-stream.c',HERE/'audio-ip6.c',HERE/'tests/microphone-uplink-arm.c']")
exec(compile(source,str(parent),'exec'))
for name in ['microphone-uplink.c','microphone-uplink.h','../usb-sky-menu/source-replacement/runtime/microphone.c','../usb-sky-menu/source-replacement/runtime/microphone.h']:pins[str((HERE/name).resolve().relative_to(ROOT))]=sha(HERE/name)
def mic(op):
 u.reg_write(UC_ARM_REG_R0,op);u.reg_write(UC_ARM_REG_SP,0x40ff000);u.reg_write(UC_ARM_REG_LR,0x300000);u.emu_start(sym['Mic'],0x300000,count=10000000);assert u.reg_read(UC_ARM_REG_PC)==0x300000;return u.reg_read(UC_ARM_REG_R0)
def meter():mic(3);return list(struct.unpack('<16I',raw('mic_meta',64)))
def decrypt():
 p=raw('sent',word('sent_bytes'));nonce=p[-8:];return p,ChaCha20Poly1305(bytes(range(32,64))).decrypt(bytes(4)+nonce,p[12:-8],p[4:12])
call(9);assert mic(0)==2;assert call(0)==0 and call(2)==0 and call(3)==0
put('mic_gain',512);assert mic(0)==0
pcm=struct.pack('<320h',*[i*150-24000 for i in range(320)]);put('payload',pcm)
assert mic(1)==0;packet,decoded=decrypt();expected=struct.pack('>320h',*[max(-32768,min(32767,(i*150-24000)*2)) for i in range(320)]);assert decoded==expected and meter()[4:7]==[32768,24000,101] and meter()[9]==1
nonce=int.from_bytes(packet[-8:],'little');assert nonce==0
assert mic(1)==3 and word('sends')==1
put('mic_sequence',2);put('mic_captured',700);assert mic(1)==3 and word('sends')==1
put('mic_captured',1000);put('send_error',1);assert mic(1)==1 and word('sends')==2
put('mic_sequence',3);assert mic(1)==1 and word('sends')==2
put('send_error',0);assert call(1) in (0,1);packet,decoded=decrypt();assert int.from_bytes(packet[-8:],'little')==1 and decoded==expected
mic(2);assert meter()[0]==0 and meter()[3]==0 and meter()[9]==1
put('mic_source',2);assert mic(0)==2;put('mic_epoch',11);assert mic(0)==0
put('mic_source',1);assert mic(1)==2;put('mic_source',2);put('mic_sequence',1);assert mic(1)==0
put('input_lease',10);assert mic(1)==3 and meter()[0]==0 and meter()[3]==0 and meter()[9]==1
call(8);state=list(struct.unpack('<32I',raw('meta',128)));assert state[0]==1 and state[4]==1 and state[10]==0
def native(op):
 u.reg_write(UC_ARM_REG_R0,op);u.reg_write(UC_ARM_REG_SP,0x40ff000);u.reg_write(UC_ARM_REG_LR,0x300000);u.emu_start(sym['Native'],0x300000,count=10000000);assert u.reg_read(UC_ARM_REG_PC)==0x300000;return u.reg_read(UC_ARM_REG_R0)
call(9);assert call(0)==0 and call(2)==0 and call(3)==0;put('mic_source',1);put('mic_epoch',12);put('mic_gain',256);assert mic(0)==0
assert native(0)==0 and native(1)==0;native(3);m=list(struct.unpack('<16I',raw('mic_meta',64)));assert m[10:13]==[3,280,1],m
packet,decoded=decrypt();assert decoded==struct.pack('>320h',*range(640,960))
put('now',1070);assert native(1)==0;native(3);m=list(struct.unpack('<16I',raw('mic_meta',64)));assert m[10:13]==[6,560,1],m
packet,decoded=decrypt();assert decoded==struct.pack('>320h',*range(1600,1920));assert native(2)==0;native(3);assert list(struct.unpack('<16I',raw('mic_meta',64)))[12:14]==[0,0]
for name in ['native-microphone.c','native-microphone.h','../usb-sky-menu/source-replacement/runtime/pcm-in.c']:pins[str((HERE/name).resolve().relative_to(ROOT))]=sha(HERE/name)
report=dict(passed=True,compiledARM=True,exactDSPToEncryptedRTP=True,independentPCSamplesMatched=True,gainAndClippingTested=True,staleAndDuplicateCaptureRejected=True,sameCiphertextRetry=True,sourceEpochHandover=True,inputRevocationClearsMeterAndBuffers=True,sourceSHA256=pins,nativeCaptureCallbackConnected=True,nativeCaptureAndUDPAPIsMocked=True,repacketizedNativeBuffers=2,encryptedPackets=6,partialSamplesRetained=280,physicalMicrophoneTested=False,scope='Production waveIn capture owner/callback and packetizer, mono PCM microphone DSP/uplink and RTP encryption execute together as ARM; capture hardware and UDP APIs are explicit fixtures. No physical microphone or factory source acquisition claim.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))

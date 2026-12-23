"""Execute the firmware AMS client against NimBLE fixtures; decode its USB mailbox independently."""
from pathlib import Path
import ctypes,hashlib,json,struct,subprocess,time,zlib
ROOT=Path(__file__).resolve().parents[2];HERE=Path(__file__).resolve().parent
out=HERE/'ams-tests'/str(time.time_ns());out.mkdir(parents=True)
fixture=HERE/'ams-fixture.h'
for name in ['freertos/FreeRTOS.h','freertos/task.h','esp_log.h','esp_timer.h','host/ble_hs.h','nimble/nimble_port.h']:
    path=out/'include'/name;path.parent.mkdir(parents=True,exist_ok=True);path.write_text('#include "'+fixture.as_posix()+'"\n')
source=HERE/'ams-client-test.c';dll=out/'ams-client.dll';zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
subprocess.run([str(zig),'cc','-shared','-O1','-Wall','-Werror','-Wno-unused-function','-I'+str(out/'include'),'-I'+str(HERE),'-I'+str(HERE.parent/'shared'),'-I'+str(HERE/'firmware/main'),str(source),'-o',str(dll)],check=True)
lib=ctypes.CDLL(str(dll));lib.Run.restype=ctypes.c_uint
result=lib.Run();assert result==0,('AMS fixture line',result)
def mailbox(which):
    b=(ctypes.c_uint8*192)();lib.Golden(b,which);return bytes(b)
def decode(p):
    """Reference decoder for cloud/API.md 'Now playing (USB)'."""
    assert len(p)==192 and p[:4]==b'AZNP' and p[4]==1
    assert struct.unpack_from('<I',p,188)[0]==zlib.crc32(p[:188]),'CRC32 (IEEE, as zlib) over bytes 0..187'
    assert p[7]==0 and p[30:32]==b'\0\0'
    flags,state=p[5],p[6];gen,dur,elapsed,rate,age=struct.unpack_from('<IIIiI',p,8);tl,al=p[28],p[29]
    assert tl<=80 and al<=76 and not any(p[32+tl:112]) and not any(p[112+al:188])
    return dict(flags=flags,state=state,generation=gen,duration_ms=dur,elapsed_ms=elapsed,rate_milli=rate,age_ms=age,
                title=p[32:32+tl].decode('utf-8'),artist=p[112:112+al].decode('utf-8'))
a=decode(mailbox(0))
assert a['flags']==7 and a['state']==1 and a['duration_ms']==354947 and a['elapsed_ms']==12500 and a['rate_milli']==1000 and a['age_ms']==2250,a
assert a['title']=='Bohemian Rhapsody' and a['artist']=='Queen',a
b=decode(mailbox(1))
assert b['title']=='Agætis byrjun' and b['artist']=='Björk Live ',b
assert b['generation']>a['generation'] and not b['flags']&4 and b['state']==255,b
files=[source,fixture,HERE/'firmware/main/ams_client.c',HERE/'firmware/main/ams_client.h',HERE/'firmware/main/now_playing.h',HERE.parent/'shared/bridge_protocol.h',Path(__file__)]
report=dict(passed=True,sourceSHA256={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in files},
 decodedMailboxes=[a,b],
 checks=['listener registered from the NimBLE host queue only after host sync','discovery only on an encrypted, authenticated and bonded link; one attempt per link',
  'AMS service, Entity Update characteristic and its CCCD found by UUID inside the service range','CCCD notify, then Track (Artist, Title, Duration), then Player (PlaybackInfo) subscriptions, one write at a time',
  'notifications accepted from the Track subscription onward, only from the bonded link and Entity Update handle',
  'Title/Artist/Duration and PlaybackInfo state, rate, elapsed parsed to integers; malformed values rejected without generation change',
  'empty PlaybackInfo clears player state; unknown state and negative elapsed handled; oversized duration saturates',
  'mailbox truncation at UTF-8 boundaries, iPhone truncation flag kept, incomplete trailing UTF-8 trimmed, control bytes blanked',
  'disconnect clears the mailbox and advances generation; stale notifications ignored',
  'missing service, missing notify property, missing CCCD and write errors stop without retries',
  '192-byte mailbox decoded independently in Python (zlib CRC32, field layout, zero padding)'],
 scope='Actual ams_client.c and now_playing.h execute on the host with NimBLE GAP/GATT fixtures. No iPhone, radio, Xtensa execution or USB transfer; the 0x4b dispatch in main.c is covered by the firmware build only.')
(out/'validation.json').write_text(json.dumps(report,indent=2,ensure_ascii=False)+'\n',encoding='utf-8');(HERE/'ams-client-validation.json').write_text(json.dumps(report,indent=2,ensure_ascii=False)+'\n',encoding='utf-8');print(json.dumps(report,indent=2))

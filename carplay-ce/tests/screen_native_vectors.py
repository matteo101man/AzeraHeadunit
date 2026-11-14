"""Synthetic phone screen: real WVGA H.264, independent HKDF and AEAD."""
from pathlib import Path
import hashlib,json,re,shutil,struct,subprocess
from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
def annex_nals(p):return [n for n in re.split(b'\x00\x00\x00?\x01',p) if n]
def avcc_nals(p):
 out=[];at=0
 while at<len(p):
  assert at+4<=len(p);n=int.from_bytes(p[at:at+4],'big');at+=4;assert n and n<=len(p)-at;out.append(p[at:at+n]);at+=n
 return out
def run(cmd):
 r=subprocess.run([str(x) for x in cmd],capture_output=True);assert not r.returncode,r.stderr.decode(errors='replace');return r.stdout
def pixels(ffmpeg,path):return run([ffmpeg,'-v','error','-i',path,'-pix_fmt','yuv420p','-f','rawvideo','-'])
def create(share):
 ffmpeg=Path(shutil.which('ffmpeg'));source=share/'source.h264'
 run([ffmpeg,'-v','error','-f','lavfi','-i','testsrc2=size=800x480:rate=30','-frames:v','6','-c:v','libx264','-profile:v','baseline','-level','3.1','-pix_fmt','yuv420p','-preset','ultrafast','-tune','zerolatency','-x264-params','aud=1:repeat-headers=1:threads=1:keyint=3','-f','h264','-y',source])
 nals=annex_nals(source.read_bytes());sps=next(n for n in nals if n[0]&31==7);pps=next(n for n in nals if n[0]&31==8);groups=[]
 for n in nals:
  if n[0]&31==9:groups.append([])
  assert groups;groups[-1].append(n)
 assert len(groups)==6
 config=bytes([1,sps[1],sps[2],sps[3],255,225])+struct.pack('>H',len(sps))+sps+b'\1'+struct.pack('>H',len(pps))+pps
 (share/'config.expected').write_bytes(config);shared=bytes(range(32));identifier=b'71';key=HKDF(hashes.SHA512(),32,b'DataStream-Salt'+identifier,b'DataStream-Output-Encryption-Key').derive(shared);(share/'key.expected').write_bytes(key)
 def header(op,n):h=bytearray(128);struct.pack_into('<I',h,0,n);h[4]=op;return bytes(h)
 atom=struct.pack('>I',len(config)+8)+b'avcC'+config;wire=header(1,len(atom))+atom+header(9,3)+b'lab'
 frames=[]
 for i,group in enumerate(groups):
  p=b''.join(struct.pack('>I',len(n))+n for n in group);(share/f'frame-{i+1}.expected').write_bytes(p);h=header(0,len(p)+16);wire+=h+ChaCha20Poly1305(key).encrypt(bytes(4)+struct.pack('<Q',i),p,h);frames.append(len(p))
 (share/'screen-wire.bin').write_bytes(wire);decoded=pixels(ffmpeg,source);assert len(decoded)==6*800*480*3//2
 meta=dict(frames=6,width=800,height=480,format='yuv420p',profile='Baseline',wireBytes=len(wire),frameBytes=frames,decodedBytes=len(decoded),decodedSHA256=hashlib.sha256(decoded).hexdigest(),ffmpeg=str(ffmpeg),ffmpegSHA256=hashlib.sha256(ffmpeg.read_bytes()).hexdigest(),fixtureOnly=True)
 (share/'screen-vectors.json').write_text(json.dumps(meta,indent=2)+'\n');return meta
def verify_decoded(share,meta):
 nals=[]
 for i in range(1,7):
  p=(share/f'frame-{i}.bin').read_bytes();assert p==(share/f'frame-{i}.expected').read_bytes();nals+=avcc_nals(p)
 rebuilt=share/'received.h264';rebuilt.write_bytes(b''.join(b'\0\0\0\1'+n for n in nals));decoded=pixels(meta['ffmpeg'],rebuilt);assert len(decoded)==meta['decodedBytes'] and hashlib.sha256(decoded).hexdigest()==meta['decodedSHA256'];return True

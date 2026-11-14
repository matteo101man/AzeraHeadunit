"""Build a separate experiment from the current GMarket scene. No deployment."""
from pathlib import Path
import hashlib,json,math,re,shutil,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
SRC=HERE/'scene';OUT=HERE/'candidate';SRC.mkdir(exist_ok=True);OUT.mkdir(exist_ok=True)
current=ROOT/'usb-sky-menu/source-local/scene'
for p in current.iterdir():
 if p.suffix in ('.c','.h'):shutil.copyfile(p,SRC/p.name)
shutil.copyfile(HERE/'spectrum.c',SRC/'spectrum.c')
tables=''
for name,values in [('cos',[round(math.cos(2*math.pi*i/1024)*32767) for i in range(512)]),
 ('sin',[round(math.sin(2*math.pi*i/1024)*32767) for i in range(512)]),
 ('hann',[round((.5-.5*math.cos(2*math.pi*i/1023))*32767) for i in range(1024)])]:
 tables+=f'static const short music_{name}[]={{'+','.join(map(str,values))+'};\n'
(SRC/'spectrum-tables.h').write_text(tables)
original=ROOT/'My Device/DiskA/application/AV/LibMMCodec.dll';pe=pefile.PE(str(original))
anchors='typedef struct{U32 rva;unsigned char bytes[16];} MUSICANCHOR;\nstatic const MUSICANCHOR music_anchors[]={\n'
for va in (0x1163e8,0x116bc4,0x1149ec,0x115fa8):
 rva=va-pe.OPTIONAL_HEADER.ImageBase
 anchors+=f'{{0x{rva:x},{{'+','.join(map(str,pe.get_data(rva,16)))+'}},\n'
(SRC/'codec-anchors.h').write_text(anchors+'};\n')
s=(SRC/'plugin.c').read_text()
s=s.replace('static U32 started;','extern H OpenProcess(U32,int,U32);\nextern int ReadProcessMemory(H,const void*,void*,U32,U32*);\n#include "spectrum.c"\nstatic U32 started;',1)
old='beat_bob=0; /* Internal playback PCM not connected yet. No microphone fallback. */'
if old in s:s=s.replace(old,'music_update(GetTickCount());beat_bob=0;')
else:
 assert '#include "music-spectrum.c"' in s
 s=s.replace('#include "music-spectrum.c"','')
s=s.replace('int i,j,sway=wobble(phase*2,2),strum=wobble(phase*4,5),turn=34+wobble(phase*2,10);',
 'int i,j,sway=0,strum=music_available?music_strum:0,turn=34;')
s=s.replace('if(gaze_x||gaze_y||beat_bob){','if(gaze_x||gaze_y||beat_bob||music_available){')
s=s.replace('voice_close();earcon_close();beat_close();release_surface();', 'music_close();voice_close();earcon_close();beat_close();release_surface();')
s=s.replace('if(why==0){voice_close();', 'if(why==0){music_close();voice_close();')
(SRC/'plugin.c').write_text(s)
b=(current/'build.py').read_text()
b=re.sub(r'^OUT=.*$',lambda _:f'OUT=Path({OUT.as_posix()!r});OUT.mkdir(exist_ok=True)',b,flags=re.M)
(SRC/'build.py').write_text(b)
subprocess.run([sys.executable,str(SRC/'build.py')],check=True)
report={'baseline_scene_sha256':hashlib.sha256((current/'plugin.c').read_bytes()).hexdigest(),
 'codec_sha256':hashlib.sha256(original.read_bytes()).hexdigest(),
 'experiment_sha256':hashlib.sha256((OUT/'AzeraScene.dll').read_bytes()).hexdigest(),
 'scope':'Read-only decoder PCM observer, FFT, eased jointed strumming and decorative looping head nod; no Bluetooth/radio PCM feed',
 'deployed':False}
(OUT/'spectrum-build.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))

"""Record an offline A-to-B GPS simulation through production navigation C.
No frames are interpolated or generated from a separate map implementation.
This is a desktop software-GDI preview, not a measurement of device frame rate.
"""
from pathlib import Path
import argparse,hashlib,json,queue,runpy,shutil,subprocess,threading,time
from PIL import Image,ImageDraw,ImageFont

HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
parser=argparse.ArgumentParser();parser.add_argument('--style',choices=['baseline','daylight','night','hybrid'],default='daylight');args=parser.parse_args();style=['baseline','daylight','night','hybrid'].index(args.style)
OUT=HERE/'build/nav-map/drive-simulation'/args.style;OUT.mkdir(parents=True,exist_ok=True)
MAP=Path('D:/AzeraMapBuild/out/fort-gordon/GA.azmap');ROUTE=Path('D:/AzeraMapBuild/out/fort-gordon/GA.azroute');FPS=12
runpy.run_path(str(HERE/'tests/nav-map-font.py'))['write_font'](HERE/'build/nav-map/host-font.h')
files=['ui/nav-car-motion.c','ui/nav-favorites.c','ui/nav-places.c','ui/nav-map.c','ui/nav-theme.c','ui/nav-aerial.c','assets/navigation-slim/packed.h','ui/nav-surfaces.c','assets/road-surfaces/packed.h','ui/nav-route.c','ui/nav-turn-icon.c','ui/nav-destination.c','ui/nav-car-mesh.h','ui/nav-scenery.c',
       'ui/nav-labels3d.c','ui/nav-road-text.c','ui/nav-controls.c','ui/nav-art.c',
       'assets/navigation/packed.h','assets/aero-v2/packed.h','tests/nav-map-host.c',
       'tests/nav-drive-host.c','ui/pages.c','ui/aero-icons.c']
pins={f:hashlib.sha256((HERE/f).read_bytes()).hexdigest() for f in files}
exe=OUT/'nav-drive.exe'
subprocess.run([str(ROOT/'analysis/collector-tools/ziglang/zig.exe'),'cc','-O2',
    '-fshort-wchar','-Wno-unused-function','-Wno-int-to-void-pointer-cast',
    '-o',str(exe),str(HERE/'tests/nav-drive-host.c')],check=True)
ffmpeg=shutil.which('ffmpeg')
if not ffmpeg:raise RuntimeError('ffmpeg is required')
video=OUT/'Building-38300-to-Commissary.mp4'
enc_log=(OUT/'encode.log').open('wb')
encoder=subprocess.Popen([ffmpeg,'-hide_banner','-loglevel','warning','-y',
    '-f','rawvideo','-pixel_format','rgb24','-video_size','800x536','-framerate',str(FPS),
    '-i','pipe:0','-an','-c:v','libx264','-preset','fast','-crf','18','-pix_fmt','yuv420p',
    '-movflags','+faststart',str(video)],stdin=subprocess.PIPE,stderr=enc_log)
# Commissary building centroid from the same local Georgia OSM extract.
sim=subprocess.Popen([str(exe),str(MAP),str(ROUTE),'33.40982453','-82.13724694',str(FPS),str(style)],stdout=subprocess.PIPE,stderr=subprocess.PIPE)
events=[]
def read_events():
    with (OUT/'telemetry.jsonl').open('w') as f:
        for line in iter(sim.stderr.readline,b''):
            text=line.decode('utf-8','replace');f.write(text);f.flush()
            try:events.append(json.loads(text))
            except json.JSONDecodeError:pass
reader=threading.Thread(target=read_events,daemon=True);reader.start()
font=ImageFont.truetype('C:/Windows/Fonts/segoeui.ttf',14)
strip=Image.new('RGB',(800,56),'#172b3f');draw=ImageDraw.Draw(strip)
draw.text((16,5),'SIMULATED DRIVE  |  Building 38300 to Commissary',font=font,fill='#eef8f4')
draw.text((16,29),'1x travel speed  |  Desktop preview; vehicle frame rate unverified',font=font,fill='#bdceda')
frame=0;start=time.monotonic();size=800*480*4
try:
    while True:
        data=bytearray()
        while len(data)<size:
            chunk=sim.stdout.read(size-len(data))
            if not chunk:break
            data.extend(chunk)
        if not data:break
        if len(data)!=size:raise RuntimeError('Partial simulation frame')
        im=Image.frombytes('RGB',(800,480),bytes(data),'raw','RGBX')
        if frame%(FPS*5)==0:im.save(OUT/('frame-%05d.png'%frame))
        canvas=Image.new('RGB',(800,536));canvas.paste(im,(0,0));canvas.paste(strip,(0,480))
        encoder.stdin.write(canvas.tobytes());frame+=1
        if frame%(FPS*10)==0:print('Recorded %ds of simulated driving (%d frames)'%(frame//FPS,frame),flush=True)
    sim.wait();reader.join(10);encoder.stdin.close();encoder.wait();enc_log.close()
    assert sim.returncode==0 and encoder.returncode==0,(sim.returncode,encoder.returncode)
    assert events[-1]['event']=='complete' and events[-1]['arrived'],events[-1]
    im.save(OUT/'arrived.png')
    assert frame==events[-1]['frames'],(frame,events[-1])
    assert all(hashlib.sha256((HERE/f).read_bytes()).hexdigest()==h for f,h in pins.items()),'Sources changed during recording'
    points=[e for e in events if 'nextTurn' in e]
    turns=sorted({e['nextTurn'] for e in points})
    report=dict(passed=True,layerStyle=args.style,video=str(video),frames=frame,fps=FPS,seconds=frame/FPS,
        route=events[0],destinationName=next(e['name'] for e in events if e.get('event')=='destination'),observedTurnIndices=turns,arrived=True,sourceSHA256=pins,
        placesSHA256=hashlib.sha256(Path('D:/AzeraMapBuild/out/surfaces/places.azpoi').read_bytes()).hexdigest(),
        mapSHA256=hashlib.sha256(MAP.read_bytes()).hexdigest(),routeSHA256=hashlib.sha256(ROUTE.read_bytes()).hexdigest(),
        simulatorSHA256=hashlib.sha256(exe.read_bytes()).hexdigest(),
        videoSHA256=hashlib.sha256(video.read_bytes()).hexdigest(),
        renderedWallSeconds=round(time.monotonic()-start,1),
        limitations=['Synthetic GPS follows the actual computed offline road route.',
          'Production map, guidance, car and camera C execute on the desktop; CE rasterization is approximated.',
          'Footer uses the same production artwork, coordinates and button layers in a host drawing adapter.',
          'Recorded frame rate is selected for the video and does not establish physical head-unit performance.',
          'Building heights and woodland trees are illustrative estimates; no voice audio is simulated.'])
    (OUT/'recording.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k not in ('sourceSHA256','limitations')},indent=2),flush=True)
finally:
    if sim.poll() is None:sim.terminate()
    if encoder.poll() is None:encoder.terminate()

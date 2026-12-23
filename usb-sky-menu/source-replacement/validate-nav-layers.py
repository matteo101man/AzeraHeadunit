"""Compare real renderer outputs, materials, native type and cached imagery."""
from pathlib import Path
import hashlib,json,re,subprocess
from PIL import Image,ImageDraw,ImageFont
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
OUT=HERE/'build/nav-map/layer-tests';OUT.mkdir(parents=True,exist_ok=True)
files=['ui/nav-theme.c','ui/nav-aerial.c','ui/nav-car-motion.c','ui/nav-favorites.c','ui/nav-places.c','ui/nav-map.c','ui/nav-route.c',
       'ui/nav-surfaces.c','ui/nav-scenery.c','ui/nav-road-text.c','ui/nav-art.c',
       'ui/nav-controls.c','ui/nav-destination.c','ui/nav-turn-icon.c','ui/pages.c',
       'assets/navigation-slim/packed.h','tests/nav-layer-trial-host.c','tests/nav-drive-host.c']
pins={p:hashlib.sha256((HERE/p).read_bytes()).hexdigest() for p in files}
exe=OUT/'nav-layer-trial.exe'
subprocess.run([str(ROOT/'analysis/collector-tools/ziglang/zig.exe'),'cc','-O2','-fshort-wchar',
    '-Wno-unused-function','-Wno-int-to-void-pointer-cast','-o',str(exe),str(HERE/'tests/nav-layer-trial-host.c')],check=True)
r=subprocess.run([str(exe),'D:/AzeraMapBuild/out/fort-gordon/GA.azmap','D:/AzeraMapBuild/out/fort-gordon/GA.azroute',str(OUT/'trial')],capture_output=True,text=True)
print(r.stdout);assert r.returncode==0 and 'ALL PASS' in r.stdout
(OUT/'run.txt').write_text(r.stdout+r.stderr)
assert re.search(r'scene=0 layer=3 .*aerial=1',r.stdout)
assert re.search(r'scene=1 layer=3 .*aerial=0',r.stdout)
names=['Illustrated baseline','Clean daylight','Night / depth layers','Cached aerial hybrid']
sheet=Image.new('RGB',(1600,544),'#f1f4ef');d=ImageDraw.Draw(sheet);font=ImageFont.truetype('C:/Windows/Fonts/segoeui.ttf',17)
frames=[]
for scene in range(2):
    digests=[]
    for style in range(4):
        path=OUT/('trial-scene%d-layer%d.ppm'%(scene,style));im=Image.open(path).convert('RGB');im.save(path.with_suffix('.png'))
        digest=hashlib.sha256(im.tobytes()).hexdigest();digests.append(digest)
        color=[(41,98,255),(49,112,212),(96,181,235),(49,112,212)][style]
        route_pixels=sum(1 for p in im.crop((0,124,710,362)).getdata() if p==color)
        assert route_pixels>20,(scene,style,route_pixels)
        frames.append(dict(scene=scene,style=names[style],sha256=digest,routePixels=route_pixels))
        x=style*400;y=scene*272;d.text((x+10,y+5),names[style],font=font,fill='#243c42');sheet.paste(im.resize((400,240),Image.Resampling.LANCZOS),(x,y+32))
    assert len(set(digests[:3]))==3
    if scene==0:assert len(set(digests))==4
    else:
        im1=Image.open(OUT/'trial-scene1-layer1.png').crop((0,0,800,340))
        im3=Image.open(OUT/'trial-scene1-layer3.png').crop((0,0,800,340))
        assert im3.tobytes()==im1.tobytes(),'Hybrid must fall back to daylight outside its cache'
sheet.save(OUT/'layer-comparison.png')
assert all(hashlib.sha256((HERE/p).read_bytes()).hexdigest()==h for p,h in pins.items())
record=dict(passed=True,frames=frames,sourceSHA256=pins,checks=[
    'Four real renderer profiles on the same Fort Gordon route position',
    'Three vector styles on the same Midtown destination approach',
    'Active route remains present in all eight frames',
    'Cached aerial is used in coverage and falls back to daylight outside coverage'],
    defaultStyle='Clean daylight',physicalHeadunitTested=False,
    imagery=json.loads(Path('D:/AzeraMapBuild/out/surfaces/aerial-provenance.json').read_text()))
(OUT/'validation.json').write_text(json.dumps(record,indent=2)+'\n');print('PASS: eight layer views, route colors, native type, aerial coverage and vector fallback')

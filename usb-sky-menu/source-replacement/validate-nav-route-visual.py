"""Run the real-data navigation drawing regression and save reviewable frames."""
from pathlib import Path
import argparse, hashlib, json, re, subprocess
from PIL import Image

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
parser=argparse.ArgumentParser();parser.add_argument('--style',choices=['baseline','daylight','night','hybrid'],default='daylight');args=parser.parse_args();style=['baseline','daylight','night','hybrid'].index(args.style)
OUT=HERE/'build/nav-map/route-visual'/args.style;OUT.mkdir(parents=True,exist_ok=True)
MAP=Path('D:/AzeraMapBuild/out/fort-gordon/GA.azmap');ROUTE=Path('D:/AzeraMapBuild/out/fort-gordon/GA.azroute')
sources=['ui/nav-car-motion.c','ui/nav-favorites.c','ui/nav-places.c','ui/nav-map.c','ui/nav-theme.c','ui/nav-aerial.c','assets/navigation-slim/packed.h','ui/nav-surfaces.c','assets/road-surfaces/packed.h','ui/nav-route.c','ui/nav-turn-icon.c','ui/nav-destination.c','ui/nav-labels3d.c','ui/nav-road-text.c',
         'ui/nav-scenery.c','ui/nav-car-mesh.h','ui/nav-controls.c','ui/nav-art.c','assets/navigation/packed.h',
         'tests/nav-map-host.c','tests/nav-route-visual-host.c']
pins={p:hashlib.sha256((HERE/p).read_bytes()).hexdigest() for p in sources}
exe=OUT/'nav-route-visual.exe'
subprocess.run([str(ROOT/'analysis/collector-tools/ziglang/zig.exe'),'cc','-O2',
    '-fshort-wchar','-Wno-unused-function','-Wno-int-to-void-pointer-cast',
    '-o',str(exe),str(HERE/'tests/nav-route-visual-host.c')],check=True)
r=subprocess.run([str(exe),str(MAP),str(ROUTE),str(OUT/'drive'),str(style)],capture_output=True,text=True)
(OUT/'run.txt').write_text(r.stdout+r.stderr)
print(r.stdout)
frames=[dict(trip=m[0],position=int(m[1]),view=m[2],camera=int(m[3]),
             remainingPoints=int(m[4]),referencePixels=int(m[5]),visiblePercent=int(m[6]))
        for m in re.findall(r'(midtown|macon|savannah|fort-gordon)-(\d+) (2D|3D) cam=(\d+) remaining=(\d+) referencePixels=(\d+) visible=(\d+)%',r.stdout)]
assert len(frames)==42 and r.returncode==0 and 'ALL PASS' in r.stdout
assert all(v['visiblePercent']>=85 and v['referencePixels']>30 for v in frames)
assert all(hashlib.sha256((HERE/p).read_bytes()).hexdigest()==h for p,h in pins.items())
for p in OUT.glob('*.ppm'):Image.open(p).crop((0,0,800,424)).save(p.with_suffix('.png'))
report=dict(passed=True,layerStyle=args.style,frames=frames,sourceSHA256=pins,
    executableSHA256=hashlib.sha256(exe.read_bytes()).hexdigest(),
    checks=['Four real Georgia routes, including Building 38300 to Augusta: start, midpoint, approach to destination and selected junctions',
            'Active ribbon stays visible over mapped buildings/trees in 2D and two chase distances',
            'Known right-angle path matches independently calculated projected pixel positions',
            'Behind-camera rejection, near-plane crossing, no ribbon above horizon, route-end clearing'],
    physicalHardwareTested=False,fixture='Simulated GPS fixes on real offline route points; software GDI',
    minimumVisiblePercent=min(v['visiblePercent'] for v in frames))
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n')
print('PASS: 42 frames; minimum unobstructed ribbon coverage %d%%'%report['minimumVisiblePercent'])

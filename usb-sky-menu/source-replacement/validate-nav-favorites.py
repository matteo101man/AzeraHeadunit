"""Exercise real offline favorites, touch handlers and the animated vehicle rig."""
from pathlib import Path
import subprocess,json,hashlib
from PIL import Image
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
OUT=HERE/'build/nav-map/favorites-tests';OUT.mkdir(parents=True,exist_ok=True)
MAP=Path('D:/AzeraMapBuild/out/fort-gordon/GA.azmap');ROUTE=MAP.with_suffix('.azroute')
files=['ui/nav-map.c','ui/nav-route.c','ui/nav-favorites.c','ui/nav-car-motion.c','ui/nav-car-mesh.h','ui/nav-destination.c','ui/nav-places.c','ui/pages.c','tests/nav-favorites-host.c','tests/nav-motion-host.c','tests/nav-drive-host.c','tests/nav-map-host.c']
pins={f:hashlib.sha256((HERE/f).read_bytes()).hexdigest() for f in files};runs={}
for name in ('motion','favorites'):
 exe=OUT/(name+'.exe');subprocess.run([str(ROOT/'analysis/collector-tools/ziglang/zig.exe'),'cc','-O2','-fshort-wchar','-Wno-unused-function','-Wno-int-to-void-pointer-cast','-o',str(exe),str(HERE/('tests/nav-'+name+'-host.c'))],check=True)
 args=[str(exe)] if name=='motion' else [str(exe),str(MAP),str(ROUTE),str(OUT/'view')]
 r=subprocess.run(args,capture_output=True,text=True);print(r.stdout+r.stderr,flush=True);assert r.returncode==0,(name,r.returncode);runs[name]=r.stdout
for p in OUT.glob('*.ppm'):Image.open(p).save(p.with_suffix('.png'))
assert all(hashlib.sha256((HERE/f).read_bytes()).hexdigest()==v for f,v in pins.items())
(OUT/'validation.json').write_text(json.dumps(dict(passed=True,runs=runs,sourceSHA256=pins,mapSHA256=hashlib.sha256(MAP.read_bytes()).hexdigest(),routeSHA256=hashlib.sha256(ROUTE.read_bytes()).hexdigest(),physicalHardwareTested=False),indent=2))

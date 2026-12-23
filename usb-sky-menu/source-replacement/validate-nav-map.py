"""2.0.21 Map page (ui/nav-map.c, ui/inflate.c) against a real AZMAP file.
1. The car's inflate decodes every tile exactly like Python's zlib.
2. The page draws downtown Atlanta from a fake GPS fix (software GDI), finds the
   street under the car, pans and zooms; the picture is saved for a look.
Needs D:/AzeraMapBuild/out/GA.azmap (analysis/navigation/azmap/build_azmap.py)."""
from pathlib import Path
import subprocess, sys, json, hashlib, zlib, struct
HERE = Path(__file__).resolve().parent
ZIG = HERE.parents[1] / 'analysis/collector-tools/ziglang/zig.exe'
MAP = Path(r'D:\AzeraMapBuild\out\fort-gordon\GA.azmap')
out = HERE / 'build/nav-map'; out.mkdir(parents=True, exist_ok=True)
import runpy
runpy.run_path(str(HERE / 'tests/nav-map-font.py'))['write_font'](out / 'host-font.h')
files = ['ui/nav-car-motion.c','ui/nav-favorites.c','ui/nav-places.c','ui/nav-map.c','ui/nav-theme.c','ui/nav-aerial.c','assets/navigation-slim/packed.h','ui/nav-surfaces.c','assets/road-surfaces/packed.h', 'ui/nav-route.c','ui/nav-turn-icon.c','ui/nav-destination.c', 'ui/inflate.c', 'ui/nav-car.h', 'ui/nav-car-mesh.h', 'ui/nav-labels3d.c', 'ui/nav-controls.c', 'ui/nav-art.c', 'assets/navigation/packed.h', 'ui/nav-road-text.c', 'ui/nav-scenery.c', 'ui/system-info.c', 'ui/pages.c', 'ui/touch-layout.h', 'tests/nav-map-host.c']
source_pins = {f: hashlib.sha256((HERE / f).read_bytes()).hexdigest() for f in files}
exe = out / 'nav-map-host.exe'
subprocess.run([str(ZIG), 'cc', '-O2', '-fshort-wchar', '-Wno-unused-function', '-Wno-int-to-void-pointer-cast', '-o', str(exe), str(HERE / 'tests/nav-map-host.c')], check=True)
ok = True
views_only = '--views-only' in sys.argv
want = []
if not views_only:
    # 1. inflate on every tile
    r = subprocess.run([str(exe), str(MAP), 'inflate'], capture_output=True, text=True); car = r.stdout.split('\n')
    with open(MAP, 'rb') as f:
        h = f.read(36); nlev = struct.unpack_from('<H', h, 6)[0]; lv = f.read(12 * nlev); want = []
        for L in range(nlev):
            size, io, ic = struct.unpack_from('<III', lv, 12 * L); f.seek(io); rows = f.read(12 * ic)
            for i in range(ic):
                key, off, n = struct.unpack_from('<III', rows, 12 * i); cur = f.tell(); f.seek(off); raw = zlib.decompress(f.read(n)); f.seek(cur)
                hsh = 2166136261
                for b in raw: hsh = ((hsh ^ b) * 16777619) & 0xffffffff
                want.append('%d %d %d %d' % (L, key, len(raw), hsh))
    got = [l for l in car if l]
    same = got == want
    print('inflate: %d tiles, car decoder %s Python zlib' % (len(want), 'matches' if same else 'DIFFERS from'))
    if not same:
        ok = False; bad = [(a, b) for a, b in zip(got, want) if a != b][:5]; print(' first differences:', bad, len(got), len(want))
# 2. render downtown Atlanta at street level, and metro level
views = [('atlanta-street', 33.7550, -84.3900, 8, []), ('atlanta-metro', 33.76, -84.40, 4, []),
         ('atlanta-3d-peachtree', 33.767397, -84.385387, 2, ['3d', '4']), ('atlanta-3d-near', 33.767397, -84.385387, 0, ['3d', '4']), ('atlanta-3d-far', 33.767397, -84.385387, 4, ['3d', '4']), ('stone-mountain-forest', 33.805, -84.149, 2, ['3d', '90'])]
for name, lat, lon, zoom, extra in views:
    ppm = out / ('%s.ppm' % name)
    r = subprocess.run([str(exe), str(MAP), 'render', str(ppm), str(lat), str(lon), str(zoom)] + extra, capture_output=True, text=True)
    print(name, r.stdout.strip())
    if r.returncode or 'ALL PASS' not in r.stdout: ok = False
    if name.startswith('atlanta-3d'):
        import re
        assert int(re.search(r'labels=(\d+)',r.stdout)[1])>0
        assert int(re.search(r'buildings=(\d+)',r.stdout)[1])>0
    if name=='stone-mountain-forest':
        import re
        assert int(re.search(r'trees=(\d+)',r.stdout)[1])>0
    try:
        from PIL import Image
        Image.open(ppm).save(out / ('%s.png' % name))
    except ImportError: pass
# Initial position is a viewport, never a counterfeit GPS fix.
r = subprocess.run([str(exe),str(MAP),'default',str(out/'fort-gordon-default.ppm')],capture_output=True,text=True)
print(r.stdout.strip())
if r.returncode or 'ALL PASS' not in r.stdout:ok=False
from PIL import Image
Image.open(out/'fort-gordon-default.ppm').save(out/'fort-gordon-default.png')
Image.open(out/'fort-gordon-default.ppm.3d.ppm').save(out/'fort-gordon-default-3d.png')
# 3. routing on the real Georgia network
ROUTE = Path(r'D:\AzeraMapBuild\out\fort-gordon\GA.azroute')
r = subprocess.run([str(exe), str(MAP), 'route', str(ROUTE), str(out / 'route.ppm')], capture_output=True, text=True)
print(r.stdout.strip())
if r.returncode or 'ALL PASS' not in r.stdout: ok = False
try:
    from PIL import Image
    Image.open(out / 'route.ppm').save(out / 'route-2d.png'); Image.open(out / 'route.ppm.3d.ppm').save(out / 'route-3d.png')
except Exception as e: print('preview:', e)
files = ['ui/nav-car-motion.c','ui/nav-favorites.c','ui/nav-places.c','ui/nav-map.c','ui/nav-theme.c','ui/nav-aerial.c','assets/navigation-slim/packed.h','ui/nav-surfaces.c','assets/road-surfaces/packed.h', 'ui/nav-route.c','ui/nav-turn-icon.c','ui/nav-destination.c', 'ui/inflate.c', 'ui/nav-car.h', 'ui/nav-car-mesh.h', 'ui/nav-labels3d.c', 'ui/nav-controls.c', 'ui/nav-art.c', 'assets/navigation/packed.h', 'ui/nav-road-text.c', 'ui/nav-scenery.c', 'ui/system-info.c', 'ui/pages.c', 'ui/touch-layout.h', 'tests/nav-map-host.c']
(HERE / ('nav-map-ui-validation.json' if views_only else 'nav-map-validation.json')).write_text(json.dumps({'passed': ok, 'map': str(MAP), 'tiles': len(want), 'inflateChecked': not views_only,
    'sources': source_pins, 'previewFonts': 'Host Comic Sans raster approximation; device uses native CE text', 'heightSource': 'Estimated 9 m; AZMAP v2 stores footprints only', 'hardwareTested': False}, indent=2))
assert all(hashlib.sha256((HERE / f).read_bytes()).hexdigest()==v for f,v in source_pins.items()), 'Sources changed during validation'
print('ALL PASS' if ok else 'FAILED'); sys.exit(0 if ok else 1)

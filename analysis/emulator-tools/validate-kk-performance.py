from pathlib import Path
import sys,json,hashlib
sys.path.insert(0,str(Path('desktop-emulator/source').resolve()))
from animated_runtime import AnimatedRuntime
r=AnimatedRuntime();first=len([c for c in r.commands if c['kind']=='Polygon'])
for _ in range(48):r.advance(1)
baseline=r.api_total;r.calls.clear()
for _ in range(16):r.advance(1)
objects=len(r.objects)-4;pixels=sum(o['width']*o['height'] for o in r.objects.values() if o['kind']=='bitmap' and o['width']>1)
report={'method':'Actual ARM DLL callbacks with CE GDI API fixtures; hardware timing unmeasured','timerTargetMs':40,'characterPoses':16,'firstPosePolygonCount':first,'cacheGdiObjects':objects,'bitmapBytesAt16bpp':pixels*2,'bitmapBytesAt32bpp':pixels*4,'steadyStateApiCallsPerPaint':(r.api_total-baseline)/16,'steadyStateAllocations':sum(r.calls.count(x) for x in ['CreateFontIndirectW','CreateSolidBrush','CreatePen','CreateCompatibleBitmap']),'steadyStatePolygonCalls':r.calls.count('Polygon'),'steadyStateTextCalls':r.calls.count('DrawTextW'),'sceneSha256':hashlib.sha256(Path('desktop-emulator/source/animated/scene.c').read_bytes()).hexdigest()}
Path('usb-sky-menu/kk-performance-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

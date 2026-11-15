"""Use dashboard PNGs as the independent encoder input, retaining codec checks."""
from pathlib import Path
import json
from draw_phone_preview import render
parent=Path(__file__).with_name('screen_native_vectors.py');code=parent.read_text()
old="'-f','lavfi','-i','testsrc2=size=800x480:rate=30'"
assert code.count(old)==1
code=code.replace(old,"'-framerate','30','-i',share/'preview-%02d.png'")
scope={'__file__':str(parent)};exec(compile(code,str(parent),'exec'),scope);encoded_create=scope['create']

def create(share):
 artwork=render(share);meta=encoded_create(share);meta.update(content='simulated-phone-dashboard',artwork=artwork)
 (share/'screen-vectors.json').write_text(json.dumps(meta,indent=2)+'\n');return meta

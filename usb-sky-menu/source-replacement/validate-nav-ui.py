"""Execute the dedicated map tab and Phone hub routing in production ARM code."""
from pathlib import Path
import contextlib, importlib.util, io, json, hashlib
HERE=Path(__file__).resolve().parent
spec=importlib.util.spec_from_file_location('phone_ui',HERE/'validate-phone-ui.py')
base=importlib.util.module_from_spec(spec)
with contextlib.redirect_stdout(io.StringIO()):spec.loader.exec_module(base)

cases=[]
for index,page in enumerate((0,1,2,3,4,31)):
    x=base.UI();x.set('gm_page',3);x.touch(80+index*128,448)
    assert x.word('gm_page')==page,(index,x.word('gm_page'))
    assert not x.word('bt_menu_open')
cases.append('All six footer targets open the correct page; navigation opens directly')
x=base.UI();x.instruction_budget=20000000;x.set('gm_page',2)
assert 'Map' not in x.paint()
x.touch(585,272)
assert x.word('gm_page')==2 and not x.word('bt_menu_open')
cases.append('Phone contains five actions; the former Map tile is inactive')
x=base.UI();x.set('gm_page',2);x.set('bt_menu_open',1);x.touch(724,448)
assert x.word('gm_page')==31 and not x.word('bt_menu_open')
cases.append('The navigation tab closes an open Phone overlay')
# Native alpha pixels, size selection, cache reuse and resource release.
x=base.UI();x.instruction_budget=20000000
for style,count in ((0,8),(1,13),(2,13)):
    x.set('gm_map_style',style)
    for size in (32,40):
        for icon in range(count):x.call('gm_map_art',1,icon,300,100,size)
assert len(x.gdi_bitmaps)==68
hashes=set()
for ptr,w,h in x.gdi_bitmaps.values():
    pixels=bytes(x.u.mem_read(ptr,w*h*4))
    assert all(max(pixels[i:i+3])<=pixels[i+3] for i in range(0,len(pixels),4))
    hashes.add(hashlib.sha256(pixels).hexdigest())
assert len(hashes)==68
x.call('gm_map_art',1,0,300,100,32);assert len(x.gdi_bitmaps)==68
x.set('gm_map_style',0);x.call('gm_map_art',1,8,300,100,32);assert len(x.gdi_bitmaps)==68
x.call('gm_map_art_release');assert len(x.gdi_deleted)==136
cases.append('All 68 baseline/day/night navigation and footer DIBs have distinct premultiplied pixels, reuse caches and release their GDI resources')
report={'passed':True,'compiledARM':True,'cases':cases,'sources':base.pins,
        'physicalHardwareTested':False,'scope':'Real production ARM page dispatch with CE API fixtures; map geometry tested by validate-nav-map.py'}
(HERE/'build/nav-map/nav-tab-arm-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k!='sources'},indent=2))

"""One-time import of the current visual source. Refuses to overwrite edits."""
from pathlib import Path
import hashlib,json,re,shutil
HERE=Path(__file__).resolve().parent
source=HERE.parent/'source-local/scene'
destination=HERE/'ui'
if (destination/'scene.c').exists():
    raise SystemExit('Maintained scene already exists; seed refused')
provenance=[]
for path in source.iterdir():
    if path.suffix not in ('.c','.h') or path.name=='plugin.c':continue
    target=destination/path.name
    if target.exists():raise SystemExit(f'Refusing overwrite: {target}')
    shutil.copyfile(path,target)
    provenance.append({'source':str(path),'sha256':hashlib.sha256(path.read_bytes()).hexdigest()})
text=(source/'plugin.c').read_text()
def replace_function(text,name,body):
    match=re.search(r'static\s+(?:void|int)\s+'+name+r'\([^;]*?\)\{',text)
    if not match:raise ValueError(name)
    start=match.start();pos=match.end();depth=1
    # These selected functions contain no brace literals or multiline comments
    # with unmatched braces. Balanced-brace replacement is checked by build.
    while depth:
        if text[pos]=='{':depth+=1
        elif text[pos]=='}':depth-=1
        pos+=1
    return text[:start]+body+text[pos:]
for name in ('controller_init','controller_poll','controller_start_default','controller_source','controller_action'):
    text=replace_function(text,name,'')
marker='static void controller_observer_apply(void);'
text=text.replace(marker,marker+'\n#include "controller-client.c"',1)
text=text.replace('static void scene(H dc){','''#include "pages.c"
static void scene(H dc){if(gm_page){gm_draw_page(dc);return;}''',1)
text=text.replace('if(!reply_active)bluetooth_menu_draw(dc);reply_bubble(dc);ripple(dc);',
                  'reply_bubble(dc);ripple(dc);gm_draw_navigation(dc);',1)
text=text.replace('logline(trace);tap_feedback(x,y);','logline(trace);tap_feedback(x,y);if(gm_page_tap(x,y)){InvalidateRect(h,0,0);return 0;}',1)
text=text.replace('music_update(GetTickCount());','/* PCM adapter awaits standalone initialization. */')
text=text.replace('controller_start_default();audio_probe();earcon_init();','controller_start_default();')
text=text.replace('fuel_debug();logline(', 'logline(',1)
text=text.replace('bluetooth_init();bluetooth_poll();bt_diag_start();','bluetooth_init();bluetooth_poll();')
# Never contact the transitional factory owner from a standalone candidate.
text=text.replace('extern H FindWindowW(const W*,const W*);','''static H gm_ui_findwindow(const W*a,const W*b){(void)a;(void)b;return 0;}
#define FindWindowW gm_ui_findwindow''')
text=text.replace('L("Azera Homebrew Radio v8")','L("G Market standalone replacement candidate")')
text=text.replace('L("Desktop launch: open from Hyundai to control audio.")','L("Standalone hardware adapter unavailable.")')
text=text.replace('L("Use Hyundai Sound / Clock for settings.")','L("Settings adapter unavailable.")')
(destination/'scene.c').write_text(text,encoding='utf-8')
(HERE/'ui-provenance.json').write_text(json.dumps(provenance,indent=2)+'\n')
print('Imported maintained G Market scene; future builds do not regenerate it')

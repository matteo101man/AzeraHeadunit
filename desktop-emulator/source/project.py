"""Small native CE app project model and ARM DLL compiler."""
from pathlib import Path
import json, subprocess, sys
ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT/'desktop-emulator'/'source'
GENERATED = SOURCE/'generated'
PROJECT = ROOT/'desktop-emulator'/'project.json'
DEFAULT = {'title': 'Azera Homebrew', 'screens': [
    {'id': 'home', 'title': 'Azera Homebrew', 'controls': [
        {'type': 'label', 'text': 'Azera Homebrew', 'rect': [32, 30, 720, 50]},
        {'type': 'label', 'text': 'Your app runs here. Edit this project on your computer.', 'rect': [32, 100, 720, 80]},
        {'type': 'button', 'text': 'Open settings', 'rect': [32, 220, 350, 70], 'action': 'settings'},
        {'type': 'button', 'text': 'Return to Hyundai', 'rect': [418, 220, 350, 70], 'action': 'close'}]},
    {'id': 'settings', 'title': 'Settings', 'controls': [
        {'type': 'label', 'text': 'Homebrew settings', 'rect': [32, 30, 720, 50]},
        {'type': 'label', 'text': 'This transition is executed by the compiled ARM DLL.', 'rect': [32, 100, 720, 80]},
        {'type': 'button', 'text': 'Back', 'rect': [32, 350, 350, 70], 'action': 'home'}]}]}

def validate(project):
    if not isinstance(project, dict) or not isinstance(project.get('title'), str) or len(project['title'])>120 or '\0' in project['title']:
        raise ValueError('Project needs a title of at most 120 characters')
    screens = project.get('screens')
    if not isinstance(screens, list) or not 1<=len(screens)<=20: raise ValueError('Use 1 to 20 screens')
    ids = [screen.get('id') for screen in screens]
    if any(not isinstance(x, str) or not x or len(x)>60 or x=='close' for x in ids) or len(set(ids))!=len(ids):
        raise ValueError('Screen IDs must be unique; close is reserved')
    for screen in screens:
        if not isinstance(screen.get('title'), str) or len(screen['title'])>120 or '\0' in screen['title']: raise ValueError('Each screen needs a title')
        controls = screen.get('controls')
        if not isinstance(controls, list) or len(controls)>40: raise ValueError('Use at most 40 controls per screen')
        for control in controls:
            if control.get('type') not in ('label', 'button'): raise ValueError('Supported controls: label, button')
            if not isinstance(control.get('text'), str) or len(control['text'])>2000 or '\0' in control['text']:
                raise ValueError('Control text must contain at most 2000 characters and no NUL')
            rect = control.get('rect')
            if not isinstance(rect, list) or len(rect)!=4 or any(type(x)!=int for x in rect): raise ValueError('Rect needs four integers')
            x,y,w,h = rect
            if x<0 or y<0 or w<1 or h<1 or x+w>800 or y+h>480: raise ValueError('Keep controls within 800 x 480')
            if control['type']=='button' and control.get('action') not in ids+['close']: raise ValueError('Button action must name a screen or close')
    return project

def load():
    return validate(json.loads(PROJECT.read_text(encoding='utf-8'))) if PROJECT.exists() else DEFAULT

def save(project):
    validate(project)
    temporary = PROJECT.with_suffix('.tmp')
    temporary.write_text(json.dumps(project, indent=2, ensure_ascii=True)+'\n', encoding='utf-8')
    temporary.replace(PROJECT)

def literal(text):
    # C UTF-16 wide literals with no injection or shell interpolation.
    return 'L("'+''.join(('\\U%08x'%ord(c)) if ord(c)>65535 else ('\\u%04x'%ord(c)) if ord(c)>127 else
        {'"':'\\"','\\':'\\\\','\n':'\\n','\r':'\\r','\t':'\\t'}.get(c,c) for c in text)+'")'

def generate(project):
    validate(project)
    template = (ROOT/'usb-menu-app'/'source'/'plugin.c').read_text()
    indices = {screen['id']: i for i,screen in enumerate(project['screens'])}
    code = ['static U32 current_screen;', 'static void showapp(U32 screen);',
            'static int appproc(H h,U32 m,U32 w,U32 l){(void)l;',
            'if(m==0x10){DestroyWindow(h);app=0;return 0;}',
            'if(m==2){app=0;return 0;}', 'if(m==0x111){switch(current_screen){']
    for i, screen in enumerate(project['screens']):
        code.append(f'case {i}: switch(w&65535){{')
        for j, control in enumerate(screen['controls']):
            if control['type']=='button':
                code.append(f'case {j+10}:')
                if control['action']=='close': code.append('DestroyWindow(h);app=0;return 0;')
                else: code.append(f'showapp({indices[control["action"]]});return 0;')
        code.append('}break;')
    code += ['}}return DefWindowProcW(h,m,w,l);}',
             'static void showapp(U32 screen){if(app&&IsWindow(app)){DestroyWindow(app);app=0;}current_screen=screen;',
             'app=CreateWindowExW(0,L("AzeraMenuAppWindow"),'+literal(project['title'])+',0x50000000,0,0,800,480,parent,0,instance,0);if(!app)return;',
             'logline(L("APP window created from Homebrew button."));switch(screen){']
    for i, screen in enumerate(project['screens']):
        code.append(f'case {i}:')
        for j, control in enumerate(screen['controls']):
            cls = 'BUTTON' if control['type']=='button' else 'STATIC'
            x,y,w,h = control['rect']
            code.append(f'CreateWindowExW(0,L("{cls}"),{literal(control["text"])},0x50000000,{x},{y},{w},{h},app,(H){j+10},instance,0);')
        code.append('break;')
    code += ['}}', 'static void openapp(void){if(!app||!IsWindow(app))showapp(0);}']
    start, end = template.index('static int appproc('), template.index('static int buttonproc(')
    return template[:start]+'\n'.join(code)+'\n'+template[end:]

def build(project):
    GENERATED.mkdir(parents=True, exist_ok=True)
    (GENERATED/'plugin.c').write_text(generate(project), encoding='utf-8')
    # Reuse the verified PE packager, but all products stay in desktop-emulator.
    template = (ROOT/'usb-collector'/'source'/'build.py').read_text()
    code = template.replace("SRC=Path(__file__).resolve().parent", f"SRC=Path({str(GENERATED)!r})")
    code = code.replace("(SRC/'collector.c')", "(SRC/'plugin.c')").replace('CollectorEntry','DllEntry')
    code = code.replace("OUT=SRC.parent/'AzeraCollector'", "OUT=ROOT/'desktop-emulator'/'native'")
    code = code.replace("exe=OUT/'AzeraCollector.exe'", "exe=OUT/'MatMessage.dll'")
    export = """
asm += ['.balign 4','export_directory:',
 '.long 0,0','.short 0,0','.long export_dllname-0x10000,1,1,1,export_funcs-0x10000,export_names-0x10000,export_ordinals-0x10000',
 'export_funcs:','.long MatM_WndProc-0x10000','export_names:','.long export_name-0x10000',
 'export_ordinals:','.short 0','export_dllname:','.asciz "MatMessage.dll"','export_name:','.asciz "MatM_WndProc"']
"""
    code = code.replace("(BUILD/'imports.s').write_text", export+"\n(BUILD/'imports.s').write_text")
    code = code.replace("entry=elf.header['e_entry']-BASE", "entry=elf.header['e_entry']-BASE\n    export_rva=next(s['st_value']-BASE for s in syms.iter_symbols() if s.name=='export_directory')")
    code = code.replace('224,0x102)', '224,0x2102)')
    code = code.replace('idata=sections[2];', "struct.pack_into('<II',header,o+96,export_rva,40)\nidata=sections[2];")
    code = code.replace('assert not pe.get_warnings(),pe.get_warnings()', "assert not [w for w in pe.get_warnings() if not w.startswith('Byte 0x00 makes up')], pe.get_warnings()")
    code = code.replace("(SRC.parent/'build-validation.json')", "(ROOT/'desktop-emulator'/'native'/'build-validation.json')")
    script = SOURCE/'build-one.py'
    script.write_text(code, encoding='utf-8')
    result = subprocess.run([sys.executable,str(script)],capture_output=True,text=True,timeout=120)
    if result.returncode: raise RuntimeError(result.stderr or result.stdout)
    return ROOT/'desktop-emulator'/'native'/'MatMessage.dll'

if __name__ == '__main__':
    project=load()
    if not PROJECT.exists(): save(project)
    print(build(project))

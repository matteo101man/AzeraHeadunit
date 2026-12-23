"""2.0.16 Korean: execute the production ARM text and lyrics code on a Korean LRC.

Checks, on the compiled collector (validate-phone-ui.py harness):
 - text with Hangul selects the head unit's HDR font (\\Windows\\hdr.ttf has all
   11172 syllables); Latin text keeps the UI font; both are cached;
 - a UTF-8 (BOM) Korean LRC parses: every line's text round-trips as UTF-16;
 - each Hangul syllable is one sung syllable: the bubble's word colours move
   through a Korean line, and syllables fold to their medial vowel for K.K.'s mouth.
Usage: python -I validate-hangul-ui.py [song.lrc]   (default: tests/fixtures/korean.lrc)
Lyrics text is compared, never printed.
"""
from pathlib import Path
import contextlib,importlib.util,io,json,re,struct,sys
HERE=Path(__file__).resolve().parent
spec=importlib.util.spec_from_file_location('phone_ui',HERE/'validate-phone-ui.py');base=importlib.util.module_from_spec(spec)
with contextlib.redirect_stdout(io.StringIO()):spec.loader.exec_module(base)
S=base.symbols

class UI(base.UI):
 def __init__(self):super().__init__();self.faces=[]
 def hook(self,u,pc,size,data):
  name=self.hooks.get(pc)
  if name=='CreateFontIndirectW':
   a=u.reg_read(base.REGS[0]);face=bytes(u.mem_read(a+28,64)).decode('utf-16le').split('\0')[0]
   height=struct.unpack('<i',bytes(u.mem_read(a,4)))[0];self.faces.append((face,-height));self.ret(0x5000+len(self.faces));return
  super().hook(u,pc,size,data)
 def wput(self,addr,text):self.u.mem_write(addr,text.encode('utf-16le')+b'\0\0')
 def wget(self,addr,cap=400):
  b=bytes(self.u.mem_read(addr,cap*2));n=0
  while n<cap and b[2*n:2*n+2]!=b'\0\0':n+=1
  return b[:2*n].decode('utf-16le')

lrc=Path(sys.argv[1]) if len(sys.argv)>1 else HERE/'tests/fixtures/korean.lrc'
raw=lrc.read_bytes();assert len(raw)<65536
lines=[]
for t in raw.decode('utf-8-sig').splitlines():
 m=re.match(r'^\[(\d+):(\d+(?:\.\d+)?)\](.*)$',t)
 if m:
  body=m[3].strip();tr=''
  if '{' in body:body,tr=body.split('{',1);body=body.strip();tr=tr.split('}',1)[0]
  lines.append((int((int(m[1])*60+float(m[2]))*1000+0.5),body,tr))
cases=[];x=UI();x.instruction_budget=400000000;T=0x7c0000;WD=0x7c1000

# fonts
for text,want in [('Volume 8',0),('안개속의 여인',1),('ㅎ',1),('Joanna',0)]:
 x.wput(T,text);assert x.call('gm_text_hangul',T,0xffffffff)==want,text
first=x.call('font_for',T,0xffffffff,22,700)
x.wput(T,'안개속의 여인');k1=x.call('font_for',T,0xffffffff,22,700);k2=x.call('font_for',T,0xffffffff,22,700)
x.wput(T,'Joanna');l1=x.call('font_for',T,0xffffffff,22,700)
assert k1==k2 and k1!=l1 and l1==first,(k1,k2,l1,first)
assert [f for f,_ in x.faces]==['Comic Sans MS','HDR'],x.faces   # one font per (size, weight, face), then cached
cases.append('Text with Hangul (syllables, jamo) selects the ROM HDR font; Latin text keeps the UI font; each is created once and cached')

# LRC parse (UTF-8 with BOM)
x.u.mem_write(S['ks_file'],raw)
assert x.call('kl_parse',S['gm_usb_song'],S['ks_file'],len(raw),2)   # KL_LRC
for k,(start,text,tr) in enumerate(lines):
 x.call('gm_usb_line_text',k,T,200);assert x.wget(T).strip()==text,k
 got=x.call('gm_usb_line_trans',k,T,200);assert (x.wget(T) if got else '')==(f'({tr})' if tr else ''),k
 assert x.call('kl_line_at',S['gm_usb_song'],start+50)==k,k
cases.append(f"A UTF-8 Korean LRC parses: all {len(lines)} lines round-trip as UTF-16 (text and any {{English}} translation) and are found at their times")

# syllables, word colours and mouth vowels
for ch,v in [('안','a'),('개','e'),('속','o'),('으','u'),('로','o'),('지','i'),('마','a'),('워','o'),('의','i')]:
 assert chr(x.call('gm_usb_fold',ord(ch)))==v,ch
x.set('gm_usb_line',0)
def states(t):
 n=x.call('gm_usb_words',0,t,T,WD);return [x.u.mem_read(WD+6*i+4,1)[0] for i in range(n)]
s0,s1=lines[0][0],lines[1][0];words=len(lines[0][1].split())
early,late=states(s0+200),states(s0+(s1-s0)*80//100)
assert len(early)==words and early[0]==1 and all(v==0 for v in early[1:]),early
assert late[-1]==1 and all(v==2 for v in late[:-1]),late
cases.append('Each Hangul syllable is one sung syllable: the bubble colours the first word at the line start and the last word near its end; syllables fold to their medial vowel for the mouth')

report=dict(passed=True,compiledARM=True,lyrics=lrc.name,lines=len(lines),cases=cases,scope='Production ARM text/lyrics code; GDI is a fixture (font requests are recorded, glyphs are not rendered)')
out=HERE/'build/hangul-tests';out.mkdir(exist_ok=True);(out/'validation.json').write_text(json.dumps(report,indent=2,ensure_ascii=False)+'\n')
print(json.dumps({k:v for k,v in report.items()},indent=2,ensure_ascii=True))

from pathlib import Path
import sys,subprocess,struct,json
ROOT=Path(__file__).resolve().parents[2];sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
from elftools.elf.elffile import ELFFile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM
from unicorn.arm_const import *
SRC=Path(__file__).resolve().parent;BUILD=SRC/'test-build';BUILD.mkdir(exist_ok=True)
code=(SRC/'desktop-launch.c').read_text()+r'''
int terminated,started,deskhidden,mode,shows,mins,restores,foregrounds,bad,taskhidden,ownerhidden,helpervisible,loopcalls;W command[100];
H FindWindowW(const W*c,const W*t){return text_same(c,L("DesktopExplorerWindow"))?(((mode==1||mode==17)&&started<=terminated)||mode==18?0:(H)20):(H)21;}
int IsWindow(H h){return h&&(mode!=5||h!=(H)10);}
int IsWindowVisible(H h){return h==(H)30?helpervisible:h==(H)10?!ownerhidden:h==(H)21?mode==7:1;}
H GetForegroundWindow(void){return (H)11;}
H GetParent(H h){return h==(H)11?(H)10:mode==8&&h==(H)10?(H)11:0;}
H GetWindow(H h,U32 w){return w==5&&h==(H)10?(H)11:0;}
U32 GetWindowThreadProcessId(H h,U32*p){*p=h==(H)20?6:mode==3?9:5;return 1;}
int GetWindowTextW(H h,W*t,int n){const W*s=h==(H)11&&mode!=2?L("IDC_SHOT_HMIRADIO"):L("Unknown");int i=0;while(s[i]&&i<n-1){t[i]=s[i];i++;}t[i]=0;return i;}
int ShowWindow(H h,int cmd){shows++;if(h==(H)20&&cmd==0)deskhidden++;if(h==(H)30&&cmd==5&&mode!=14)helpervisible=1;if(h==(H)10&&cmd==0){mins++;if(mode!=6)ownerhidden=1;}if(h==(H)10&&cmd==5){restores++;ownerhidden=0;}if(h==(H)21&&cmd==0)taskhidden++;return 0;}
int SetForegroundWindow(H h){foregrounds++;return !(mode==4&&h==(H)20);}
H GetModuleHandleW(const W*s){return (H)1;}U32 RegisterClassW(const void*p){return mode!=11;}
H CreateWindowExW(U32 a,const W*b,const W*c,U32 d,int e,int f,int g,int h,H i,H j,H k,void*l){if(!i){if(h<84||f+h>454)bad++;return mode==12?0:(H)30;}if(f+ h>76)bad++;return mode==13?0:(H)31;}
int DefWindowProcW(H h,U32 m,U32 w,U32 l){return 0;}int DestroyWindow(H h){return 1;}
int GetMessageW(void*p,H h,U32 a,U32 b){if(loopcalls++)return 0;MSG*m=p;m->hwnd=(H)30;m->msg=mode==16?0x111:0x113;m->wp=1;m->lp=0;return 1;}int TranslateMessage(const void*p){return 1;}int DispatchMessageW(const void*p){const MSG*m=p;return window_proc(m->hwnd,m->msg,m->wp,m->lp);}
void PostQuitMessage(int n){}
int CreateProcessW(const W*a,W*b,void*c,void*d,int e,U32 f,void*g,const W*h,void*i,void*j){if(!text_same(a,L("\\Windows\\explorer.exe")))bad++;if(mode==17)return 0;started++;((U32*)j)[0]=50;((U32*)j)[1]=51;return 1;}
void Sleep(U32 n){}H BeginPaint(H h,void*p){return (H)40;}int EndPaint(H h,const void*p){return 1;}int FillRect(H d,const void*r,H b){return 1;}H CreateSolidBrush(U32 c){return (H)41;}int DeleteObject(H h){return 1;}
H SelectObject(H d,H o){return 0;}int SetBkMode(H d,int m){return 1;}U32 SetTextColor(H d,U32 c){return 0;}int DrawTextW(H d,const W*s,int n,void*r,U32 f){return 1;}H CreateFontIndirectW(const void*p){return (H)42;}
int InvalidateRect(H h,const void*r,int e){return 1;}int GetClientRect(H h,void*r){return 1;}H SetCapture(H h){return 0;}int ReleaseCapture(void){return 1;}int PostMessageW(H h,U32 m,U32 w,U32 l){return 1;}int TerminateProcess(H h,U32 c){terminated++;return 1;}

W*GetCommandLineW(void){return command;}U32 GetFileAttributesW(const W*s){return 0xffffffffu;}
H CreateFileW(const W*a,U32 b,U32 c,void*d,U32 e,U32 f,H g){return(H)0xffffffffu;}
int WriteFile(H a,const void*b,U32 c,U32*d,void*e){return 0;}int FlushFileBuffers(H h){return 1;}int CloseHandle(H h){return 1;}U32 GetLastError(void){return 2;}void OutputDebugStringW(const W*s){}U32 SetTimer(H h,U32 id,U32 ms,void*p){if(id!=1||ms!=300||p)bad++;return mode==15?0:1;}int KillTimer(H h,U32 id){return 1;}
int result;H parsed;U32 parsedpid;
void Action(void){result=desktop_launch((H)11,5);}void Direct(void){result=desktop_launch(0,0);}void Root(void){result=desktop_launch((H)10,5);}
void Restore(void){result=desktop_restore();}void Parse(void){parsed=0;parsedpid=0;arguments(&parsed,&parsedpid);}
void Entry(void){}
'''
(BUILD/'harness.c').write_text(code)
(BUILD/'layout.ld').write_text('ENTRY(Entry)\nSECTIONS { . = 0x10000; .text : { *(.text*) *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) } }')
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
subprocess.run([str(zig),'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O0','-fshort-wchar','-ffreestanding','-fno-builtin','-c',str(BUILD/'harness.c'),'-o',str(BUILD/'harness.o')],check=True,capture_output=True)
subprocess.run([str(zig),'build-exe',str(BUILD/'harness.o'),'-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-T',str(BUILD/'layout.ld'),'-fentry=Entry','-femit-bin='+str(BUILD/'harness.elf')],check=True,capture_output=True)
with (BUILD/'harness.elf').open('rb') as f:
 elf=ELFFile(f);sections=[(s['sh_addr'],s.data()) for s in elf.iter_sections() if s['sh_flags']&2 and s['sh_type']!='SHT_NOBITS'];symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
class Fixture:
 def __init__(self,mode=0):
  self.u=Uc(UC_ARCH_ARM,UC_MODE_ARM);self.u.mem_map(0x10000,0x50000);self.u.mem_map(0x700000,0x20000)
  for a,d in sections:self.u.mem_write(a,d)
  self.set('mode',mode)
 def set(self,n,v):self.u.mem_write(symbols[n],struct.pack('<I',v))
 def get(self,n):return struct.unpack('<I',self.u.mem_read(symbols[n],4))[0]
 def call(self,n):
  self.u.reg_write(UC_ARM_REG_SP,0x71fff0);self.u.reg_write(UC_ARM_REG_LR,0x5fff0);self.u.emu_start(symbols[n],0x5fff0,count=300000);assert not self.get('bad');return self.get('result')
results=[]
for mode,label in [(11,'class failure'),(12,'return window failure'),(13,'return button failure')]:
 f=Fixture(mode);f.call('DesktopLaunchEntry');assert f.get('mins')==0;results.append({'case':label+' preserves visible OEM','passed':True})
f=Fixture(14);f.call('DesktopLaunchEntry');assert f.get('mins')==0;results.append({'case':'invisible Return control refuses before hiding OEM','passed':True})
f=Fixture(15);f.call('DesktopLaunchEntry');assert f.get('mins')==0;results.append({'case':'timer failure preserves OEM','passed':True})
f=Fixture(16);f.call('DesktopLaunchEntry');assert f.get('mins')==0;results.append({'case':'Return before timer cancels transition without hiding OEM','passed':True})
f=Fixture();f.call('DesktopLaunchEntry');assert f.get('mins')==1 and f.get('restores')==1;results.append({'case':'native-caption-sized Return control and message-loop exit restore','passed':True})
def check(name,fn):fn();results.append({'case':name,'passed':True})
for action in ['Action','Root','Direct']:
 def normal(action=action):
  f=Fixture();assert f.call(action)==1 and f.get('mins')==1;assert f.call('Restore')==1 and f.get('restores')==1 and f.get('taskhidden')==1
 check(action+' restores exact root and hidden taskbar',normal)
for mode,name in [(17,'shell start failure'),(18,'shell window never appears'),(2,'unrecognized owner'),(3,'mismatched PID'),(8,'cyclic ancestor')]:
 def refused(mode=mode):
  f=Fixture(mode);assert f.call('Action')==0 and f.get('shows')==0 and (mode in (17,18) or f.get('started')==0)
 check(name+' changes no windows',refused)
def noshell():
 f=Fixture(1);assert f.call('Action')==1 and f.get('started')==1 and f.get('mins')==1
 assert f.call('Restore')==1 and f.get('restores')==1 and f.get('taskhidden')==1 and f.get('deskhidden')==1 and f.get('terminated')==1
 f.set('mins',0);f.set('deskhidden',0);assert f.call('Action')==1 and f.get('started')==2 and f.get('mins')==1
 assert f.call('Restore')==1 and f.get('deskhidden')==1 and f.get('terminated')==2
 f=Fixture();assert f.call('Action')==1 and f.call('Restore')==1 and f.get('started')==0 and f.get('terminated')==0
check('car normal boot without CE shell: helper starts explorer, closes it on Return, starts it again next time; an existing shell is never closed',noshell)
def rollback():
 f=Fixture(4);assert f.call('Action')==0 and f.get('mins')==1 and f.get('restores')==1
check('failed desktop foreground rolls OEM back',rollback)
def hidefailure():
 f=Fixture(6);assert f.call('Action')==0 and f.get('mins')==1 and f.get('restores')==1 and f.get('foregrounds')==1
check('unsupported hide refuses desktop transition and restores owner',hidefailure)
def vanished():
 f=Fixture();assert f.call('Action')==1;f.set('mode',5);before=f.get('shows');assert f.call('Restore')==0 and f.get('shows')==before
check('vanished owner refuses stale restore',vanished)
def double():
 f=Fixture();assert f.call('Action')==1;before=f.get('shows');assert f.call('Action')==0 and f.get('shows')==before
check('same helper cannot overwrite restore owner',double)
for command,expected,pid in [('--owner 123 45',123,45),('--owner 4294967295 5',4294967295,5),('--owner 4294967296 5',0,0),('unrelated',0,0)]:
 def parse(command=command,expected=expected,pid=pid):
  f=Fixture();f.u.mem_write(symbols['command'],command.encode('utf-16le')+b'\0\0');f.call('Parse');assert f.get('parsed')==expected and f.get('parsedpid')==pid
 check('parse '+command,parse)
(SRC.parent/'launcher-validation.json').write_text(json.dumps({'method':'Actual compiled ARMv4T control code with CE window API fixtures','cases':results,'physical_device_tested':False},indent=2)+'\n')
print(f'{len(results)} ARM launcher cases passed')

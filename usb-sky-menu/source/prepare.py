"""Build native Azera USB EXE + OEM plugin from the same CE scene source."""
from pathlib import Path
import sys,subprocess,shutil
ROOT=Path(__file__).resolve().parents[2]
SRC=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT/'desktop-emulator/source'))
from animated_build import build
dll=build()
out=SRC.parent/'AzeraSkyMenu';out.mkdir(exist_ok=True)
shutil.copyfile(dll,out/'MatMessage.dll')
plugin=(ROOT/'desktop-emulator/source/animated/plugin.c').read_text(encoding='utf-8')
prefix=plugin[:plugin.index('static int usable(')]
# Standalone app has its own message queue; the DLL never quits the OEM queue.
scene=(ROOT/'desktop-emulator/source/animated/scene.c').read_text(encoding='utf-8')
scene=scene.replace('0x50000000,0,0,800,480,parent','0x90000000,0,0,800,480,0')
scene=scene.replace('CreateWindowExW(0,L("AzeraMenuAppWindow")','CreateWindowExW(8,L("AzeraMenuAppWindow")')
tail=r'''
extern int GetMessageW(MSG*,H,U32,U32);
extern int TranslateMessage(const MSG*);
extern int DispatchMessageW(const MSG*);
extern void PostQuitMessage(int);
extern void ExitThread(U32);
extern U32 GetModuleFileNameW(H,W*,U32);
extern int PostMessageW(H,U32,U32,U32);
static U32 selftest,step,testfailed;
static int standaloneproc(H h,U32 m,U32 w,U32 l){
 if(selftest&&m==0x113&&w==99){
  if(step){
   if(selected!=(int)step-1){testfailed=1;logline(L("Azera native CE selftest FAIL highlight."));}
   else logline(L("Azera native CE selftest PASS highlight."));
  }
  if(step<5){PostMessageW(h,0x202,0,116|((72+step*82)<<16));step++;}
  else {
   KillTimer(h,99);
   if(!frame){testfailed=1;logline(L("Azera native CE selftest FAIL animation."));}
   else logline(L("Azera native CE selftest PASS animation."));
   PostMessageW(h,0x202,0,700|(450<<16));
  }
  return 0;
 }
 int result=appproc(h,m,w,l);
 if(m==2){
  if(selftest){KillTimer(h,99);if(timer||surface||bitmap||app){testfailed=1;logline(L("Azera native CE selftest FAIL cleanup."));}
   else logline(L("Azera native CE selftest PASS close and GDI cleanup."));}
  PostQuitMessage(0);
 }
 return result;
}
__attribute__((used)) void CollectorEntry(void){
 WC c={0};MSG m;int code;W path[260]={0};U32 n,i;
 n=GetModuleFileNameW(0,path,260);
 if(n>=20&&n<260){const W*suffix=L("AzeraSkyMenuTest.exe");U32 size=20;selftest=1;
  for(i=0;i<size;i++)if(path[n-size+i]!=suffix[i])selftest=0;}
 instance=GetModuleHandleW(0);c.instance=instance;c.brush=(H)6;
 c.name=L("AzeraMenuAppWindow");c.proc=(void*)standaloneproc;
 if(!RegisterClassW(&c)){ExitThread(1);return;}
 openapp();if(!app){ExitThread(1);return;}
 if(selftest){logline(L("Azera native CE selftest start."));if(!SetTimer(app,99,800,0))testfailed=1;}
 while((code=GetMessageW(&m,0,0,0))>0){TranslateMessage(&m);DispatchMessageW(&m);}
 if(app)DestroyWindow(app);
 if(selftest)logline(testfailed?L("Azera native CE selftest RESULT FAIL."):L("Azera native CE selftest RESULT PASS."));
 ExitThread(code<0||testfailed?1:0);
}
'''
# The standalone preview has no runtime log or OEM attachment; compile only the
# types/API declarations it needs. The scene's logger is a no-op in this target.
prefix=prefix[:prefix.index('static H instance,button')]
prefix+='extern void OutputDebugStringW(const W*);\nstatic H instance,app,parent;\nstatic void logline(const W*s){OutputDebugStringW(s);}\n'
(SRC/'collector.c').write_text('#define AZERA_STANDALONE\n'+prefix+scene+tail,encoding='utf-8')
subprocess.run([sys.executable,str(SRC/'build.py')],check=True)

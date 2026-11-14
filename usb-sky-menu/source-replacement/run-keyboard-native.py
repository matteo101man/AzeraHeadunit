"""Extend the original-ROM lifecycle probe with real native keyboard routing."""
from pathlib import Path
HERE=Path(__file__).resolve().parent
source=(HERE/'run-native.py').read_text()
anchor=' session=SendMessageW(controller,0x8401,1,0);if(!session){finish(0);return;}q[3]=session;'
assert source.count(anchor)==1
probe=r'''
 /* Native key messages, no direct assignment to app page/focus state. */
 step=50;pen_tap(app,(448u<<16)|552u);Sleep(500);SendMessageW(app,0xf,0,0);
 if(SendMessageW(controller,0x8401,17,0)!=3){finish(0);return;}
 step=51;SendMessageW(app,0x100,9,0);Sleep(100);SendMessageW(app,0xf,0,0);
 SendMessageW(app,0x100,39,0);Sleep(100);SendMessageW(app,0xf,0,0);
 SendMessageW(app,0x100,13,0);Sleep(500);detail[0]=SendMessageW(controller,0x8401,17,0);detail[1]=(U32)GetForegroundWindow();detail[2]=(U32)app;
 if(SendMessageW(controller,0x8401,17,0)!=5){finish(0);return;}
 step=52;pen_tap(app,(448u<<16)|248u);Sleep(500);SendMessageW(app,0xf,0,0);
 SendMessageW(app,0x100,9,0);Sleep(80);SendMessageW(app,0xf,0,0);
 SendMessageW(app,0x100,9,0);Sleep(80);SendMessageW(app,0xf,0,0);
 SendMessageW(app,0x100,9,0);Sleep(80);SendMessageW(app,0xf,0,0);
 SendMessageW(app,0x100,9,0);Sleep(80);SendMessageW(app,0xf,0,0);
 SendMessageW(app,0x100,32,0);Sleep(500);
 detail[0]=SendMessageW(controller,0x8401,17,0);if(detail[0]!=13){finish(0);return;}
 OutputDebugStringW(L("GM NATIVE KEYBOARD FOCUS NAVIGATION PASS"));
 pen_tap(app,(448u<<16)|96u);Sleep(250);
'''
source=source.replace(anchor,probe+anchor).replace("seconds=85,","seconds=105,")
source=source.replace("OUT.mkdir(exist_ok=True);shutil.copyfile(console,OUT/'native-console.txt')","report['nativeKeyboardFocusNavigationTested']=passed;report['physicalUSBHIDTested']=False;report['baseRunnerSHA256']=hashlib.sha256((HERE/'run-native.py').read_bytes()).hexdigest()\nOUT.mkdir(exist_ok=True);shutil.copyfile(console,OUT/'native-console.txt')")
exec(compile(source,str(Path(__file__)), 'exec'))

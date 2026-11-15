"""Execute the original driver's interrupt loop to identify its DMA half contract."""
from pathlib import Path
loader=Path(__file__).with_name('validate_audio_clock.py');text=loader.read_text().split('rates=[];context=',1)[0].replace('u.hook_add(UC_HOOK_CODE,hook)','code_hook=u.hook_add(UC_HOOK_CODE,hook)');exec(compile(text,str(loader),'exec'))
OUT=ROOT/'carplay-ce/build/audio-dma-half-tests';OUT.mkdir(parents=True,exist_ok=True);u.hook_del(code_hook);waits=0;halves=[];calls=[]
def irq_hook(uc,pc,size,data):
 global waits
 if pc==0xc0877f48:halves.append(uc.reg_read(UC_ARM_REG_R1));ret(1)
 elif pc in api:
  name=api[pc];calls.append(name)
  if name=='WaitForSingleObject':waits+=1;ret(0 if waits==1 else 258)
  elif name in ['InterruptDone','DmaInterruptDone','EnterCriticalSection','LeaveCriticalSection']:ret(0)
  else:raise AssertionError('Unexpected IRQ API '+name)
imported_modules=[]
for target,(dll,entry) in zip(api,[(d.dll.decode(),e) for d in pe.DIRECTORY_ENTRY_IMPORT for e in d.imports]):
 if not entry.name:
  module=ROOT/'analysis/firmware/os-extracted/fs/Windows'/dll;imported_modules.append(module);names={e.ordinal:e.name.decode() for e in pefile.PE(str(module)).DIRECTORY_ENTRY_EXPORT.symbols if e.name};api[target]=names[entry.ordinal]
u.hook_add(UC_HOOK_CODE,irq_hook);context=0x20000000;dma=0x20001000;regs=0x21000000;virtual=0x22000000;physical=0x81000000;cases=[]
for flags,offset,expected in [(4,0x2080,[0]),(8,0,[1]),(12,0x2080,[0]),(12,0,[1]),(0,0,[])]:
 u.mem_write(context,bytes(0x1000));u.mem_write(dma,bytes(0x1000));u.mem_write(regs,bytes(0x1000));put(context+0xe4,77);put(context+0x158,dma);put(context+0x164,88);put(context+0xb8,virtual);put(dma,virtual);put(dma+8,physical);put(dma+0x14,regs);put(regs+0xc,flags);put(regs+0x34,physical+offset);waits=0;halves=[];calls=[]
 call(0xc0878148,[context]);assert halves==expected and waits==2;(cases.append(dict(CSR=flags,sourceCounterOffset=offset,renderedHalves=halves.copy(),APIs=calls.copy())))
paths=[*set(imported_modules),Path(__file__),loader,ROOT/'analysis/firmware/os-extracted/fs/Windows/saf7730wav.dll',ROOT/'analysis/internal-audio/corpus/saf7730wav.dll/functions/c0878148.asm',ROOT/'analysis/internal-audio/corpus/saf7730wav.dll/functions/c0877f48.asm',ROOT/'analysis/emulator-tools/cerf-source/cerf/socs/omap3530/omap3530_audio_player.cpp',ROOT/'analysis/emulator-tools/cerf-source/cerf/socs/omap3530/omap3530_sdma_base.cpp']
report=dict(passed=True,originalARMExecuted=True,interruptLoop='0xc0878148',renderer='0xc0877f48',halfBytes=0x2080,halfInterruptBit=4,frameInterruptBit=8,cases=cases,sourceSHA256={str(p.relative_to(ROOT)):sha(p) for p in paths},postDriverPCMVerified=False,scope='Unchanged original interrupt-loop instructions, with event/critical-section APIs and rendering explicitly mocked to observe half selection. Source review shows the generic audio player delivers full-frame events; exact half/frame cadence and post-driver PCM need a separate emulator test.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

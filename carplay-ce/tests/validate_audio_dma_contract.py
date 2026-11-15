"""Both original output interrupt loops select their own two 8320-byte halves."""
from pathlib import Path
previous=Path(__file__).with_name('validate_audio_dma_halves.py');text=previous.read_text().split('report=dict(',1)[0];exec(compile(text,str(previous),'exec'))
OUT=ROOT/'carplay-ce/build/audio-dma-contract-tests';OUT.mkdir(parents=True,exist_ok=True);device0=cases.copy();device1=[]
for flags,offset,expected in [(4,0x2080,[2]),(8,0,[3]),(12,0x2080,[2]),(12,0,[3]),(0,0,[])]:
 u.mem_write(context,bytes(0x1000));u.mem_write(dma,bytes(0x1000));u.mem_write(regs,bytes(0x1000));put(context+0xe8,77);put(context+0x15c,dma);put(context+0x168,88);put(context+0xb8,virtual);put(dma,virtual+0x4100);put(dma+8,physical);put(dma+0x14,regs);put(regs+0xc,flags);put(regs+0x34,physical+offset);waits=0;halves=[];calls=[]
 call(0xc0878264,[context]);assert halves==expected and waits==2;device1.append(dict(CSR=flags,sourceCounterOffset=offset,renderedHalves=halves.copy(),APIs=calls.copy()))
paths+=[previous,ROOT/'analysis/internal-audio/corpus/saf7730wav.dll/functions/c0878264.asm']
report=dict(passed=True,originalARMExecuted=True,halfBytes=8320,ringBytes=16640,halfInterruptBit=4,frameInterruptBit=8,device0Loop='0xc0878148',device1Loop='0xc0878264',device0Cases=device0,device1Cases=device1,sourceSHA256={str(p.relative_to(ROOT)):sha(p) for p in paths},scope='Unchanged original ARM interrupt loops. Event/critical-section APIs and renderer are mocked solely to record selected halves. Device 0 uses halves 0/1; device 1 uses halves 2/3 at offset 0x4100 in the same native allocation.')
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print('Both original output loops passed ten DMA-half cases')

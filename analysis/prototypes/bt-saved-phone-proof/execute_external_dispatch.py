"""Exhaust original C9 byte dispatcher and original next/previous payload parser."""
from pathlib import Path
import json,sys
ROOT=Path(__file__).resolve().parents[3]
sys.path.insert(0,str(ROOT/'analysis/prototypes/bt-route-proof'))
from execute_request_route import Original

LEAVES=(0x7bddc,0x88b04,0x77dc8,0x91d08,0x89a98,0x7a218,0x7a47c,
        0x7726c,0x77424,0x77364,0x77e44,0x7c0d8,0x6ba58,0x65918,
        0x658fc,0x636b8,0x7c568,0x5c1cc,0x5c1bc,0x5c810,0x6111c)

def state():
    arm=Original('btNeoP.exe'); arm.word(0xb5af8,0x720000)
    arm.word(0x720010,0x730000); arm.word(0x732cbc,0x740000)
    arm.word(0x732ccc,0x750000); return arm

def main():
    arm=state(); calls=[]
    for va in LEAVES:
        arm.hooks[va]=lambda a,va=va: calls.append({'address':hex(va),'args':a}) or 0
    arm.hooks[0x6893c]=lambda a:1
    table={}
    for fn in range(256):
        calls.clear(); arm.u.mem_write(0x710000,bytes([0xc9,3,fn,0,3])+bytes(128))
        arm.run(0x7c68c,fn,0x710000)
        if calls: table[f'{fn:02X}']=[c['address'] for c in calls]
    nav=state(); ops=[]
    nav.hooks[0x69770]=lambda a:ops.append(a[2]) or 0
    nav.hooks[0x82480]=lambda a:0
    payloads={}
    for value in range(256):
        ops.clear(); nav.u.mem_write(0x710000,bytes([0xc9,2,0x52,value]))
        nav.run(0x77364,0x720000,0x52,0x710000)
        if ops: payloads[str(value)]=list(ops)
    assert payloads=={'0':[5],'1':[4]}
    report={'dispatcher':'original btNeo 0x7C68C','functionBytesExecuted':256,
            'boundaryFixtures':['singleton owner object graph','module-ready getter returns 1','leaf side-effect call interception'],
            'handlerTable':table,'originalC9_52PayloadsExecuted':256,'navigationOperations':payloads,
            'limitation':'Leaf handler bodies are not executed in dispatcher table proof; static tracing establishes their roles. No physical device or live connection proof.'}
    Path(__file__).with_name('original-external-dispatch.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))

if __name__=='__main__':main()

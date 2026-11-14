"""Original ARM skip dispatcher, factory UI and module-key gates.

All owner states below are explicit synthetic fixtures, never car state claims.
OS locks, allocation, side-effect endpoints are intercepted. No OEM modifications.
"""
from pathlib import Path
import json, struct
from execute_request_route import Original
from unicorn.arm_const import UC_ARM_REG_SP

def copy(arm,a): arm.u.mem_write(a[0],bytes(arm.u.mem_read(a[1],a[2])))

def pcom(packet):
    a=Original('HGaPcomH.exe'); sent=[]
    a.u.mem_write(0x710000,packet)
    a.u.mem_write(0x710100,struct.pack('<III',0,len(packet),0x710000))
    a.word(0x720008,0xabc);a.word(0x720014,0xdef)
    a.hooks[0x17630]=lambda args:0x730000
    a.hooks[0x174ec]=lambda args:copy(a,args)
    for va in (0x17620,0x175c8):a.hooks[va]=lambda args:0
    def send(args):
        ident,size,ptr=struct.unpack('<III',bytes(a.u.mem_read(args[3],12)))
        sent.append({'hwnd':hex(args[0]),'packet':bytes(a.u.mem_read(ptr,size)).hex(),'identifier':ident})
        return 1
    a.hooks[0x17298]=send;a.run(0x126ec,0x720000,0x710100)
    assert sent==[{'hwnd':'0xdef','packet':packet.hex(),'identifier':0}]
    return sent

def skip(next_, path='external', connected=1, streaming=1, ready=1, blocked=0, cap=1):
    a=Original('btNeoP.exe');out=[];ops=[]
    owner=0x720000;ctrl=0x730000
    a.word(0xb5af8,owner);a.word(owner+0x10,ctrl)
    a.word(ctrl+0x2cbc,0x740000);a.word(0x740000,0x760000)
    a.word(ctrl+0x2ccc,0x750000);a.word(ctrl+0x2ce0,0x770000)
    a.u.mem_write(ctrl+0xd14,bytes([connected]));a.u.mem_write(ctrl+0xd17,bytes([streaming]))
    a.u.mem_write(ctrl+0x2f94,bytes([ready]));a.u.mem_write(ctrl+0x2a98,bytes([blocked]))
    a.u.mem_write(ctrl+0xcb4,b'\x01');a.u.mem_write(ctrl+0x9c0+0x41,bytes([cap]))
    for va in (0x5c32c,0x5c33c,0x5f4c4,0x5c72c):a.hooks[va]=lambda args:0
    a.hooks[0x5c810]=lambda args:copy(a,args)
    a.hooks[0x5c640]=lambda args:a.u.mem_write(args[0],bytes([args[1]&255])*args[2])
    a.hooks[0x82480]=lambda args:0
    def key(args):
        sp=a.u.reg_read(UC_ARM_REG_SP)
        vals=struct.unpack('<II',bytes(a.u.mem_read(sp,8)))
        out.append({'moduleCommand':args[2],'args':list(vals)})
        return 0
    a.hooks[0x88b04]=key
    # Hook records entry while allowing actual original dispatcher body to run.
    def watch(u,va,size,user):
        if va==0x69770:
            from unicorn.arm_const import UC_ARM_REG_R2
            ops.append(u.reg_read(UC_ARM_REG_R2))
    from unicorn import UC_HOOK_CODE
    a.u.hook_add(UC_HOOK_CODE,watch)
    if path=='external':
        a.u.mem_write(0x710000,bytes([0xc9,2,0x52,int(next_)]))
        a.run(0x7c68c,0x52,0x710000)
    else:
        a.word(0x710000+0x830,ctrl);a.hooks[0x76ee4]=lambda args:1
        a.run(0x2ee24,0x710000,int(next_))
    return {'path':path,'fixture':{'connectedD14':connected,'streamingD17':streaming,'ready2F94':ready,'blocked2A98':blocked,'capabilityProfile41':cap},'playbackOperations':ops,'moduleCommands':out}

def main():
    rows=[]
    for next_ in (False,True):
        external=skip(next_);ui=skip(next_,'factoryUI')
        expect=[{'moduleCommand':0x33,'args':[8 if next_ else 4,1]},{'moduleCommand':0x33,'args':[8 if next_ else 4,0]}]
        assert external['moduleCommands']==ui['moduleCommands']==expect
        rows.extend((external,ui))
    for kwargs in ({'connected':0},{'ready':0},{'blocked':1},{'streaming':0},{'cap':0}):
        row=skip(True,**kwargs);assert not row['moduleCommands'];rows.append(row)
    report={'PComhPrevious':pcom(bytes([0xc9,2,0x52,0])),'PComhNext':pcom(bytes([0xc9,2,0x52,1])),
            'cases':rows,'limitations':['States are synthetic fixtures, not values recovered from car.','PComH obj+14 target HWND and process delivery are boundary fixtures.','Module command endpoint is intercepted before actual serial I/O.','Factory UI gate 76EE4 is fixture enabled.'],
            'proved':'C9/52 dispatches to Bluetooth receiver, not MICOM; external next/previous generate exactly same command33 key8/key4 press-release pairs as factory PhoneMusic UI when owner guards allow.'}
    Path(__file__).with_name('original-skip-route.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))
if __name__=='__main__':main()

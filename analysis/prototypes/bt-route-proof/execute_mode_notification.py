"""Original factory response handlers, with original LibSound authority storage.

The incoming notification is an explicit protocol fixture, not a captured car
response. Only an actual notification is fed to the original handler; no test
writes Bluetooth authority 32 or btNeo's active flag directly.
"""
from pathlib import Path
import json
import struct
import hashlib
from execute_request_route import Original, ROOT
from unicorn.arm_const import UC_ARM_REG_R0, UC_ARM_REG_PC, UC_ARM_REG_LR
from unicorn import UC_HOOK_CODE


def system_notification(device):
    sound = Original('LibSound.dll')
    sound.run(0x101004, 1)  # Establish old radio via the ORIGINAL setter.
    system = Original('LibSystem.dll')
    obj = 0x720000
    system.word(obj + 8, 0x71)
    system.word(obj + 0xa0, 1)
    system.u.mem_write(0x710000,bytes([0xe0,2,0x14,device]))
    calls = []
    sound_calls = []
    # Real imported Sound routines run in a separate unchanged ARM image since
    # both factory DLLs have preferred image base 0x100000.
    def getter(a):
        sound.run(0x101014)
        return sound.u.reg_read(UC_ARM_REG_R0)
    def setter(a):
        sound.run(0x101004,a[0])
        sound_calls.append(a[0])
        return sound.u.reg_read(UC_ARM_REG_R0)
    for descriptor in __import__('pefile').PE(str(system.path)).DIRECTORY_ENTRY_IMPORT:
        for symbol in descriptor.imports:
            target = 0x780000 + len(system.hooks)*4
            system.word(symbol.address,target)
            name = symbol.name.decode() if symbol.name else str(symbol.ordinal)
            def external(a,name=name): calls.append(name); return 0
            system.hooks[target] = getter if name=='lSoundGetSoundAuthority' else setter if name=='lSoundSetSoundAuthority' else external
    system.run(0x10328c,obj,0x710000)
    authority = getter([])
    current = struct.unpack('<I',bytes(system.u.mem_read(obj+8,4)))[0]
    assert authority == (32 if device==0xc9 else 1)
    assert sound_calls == ([32] if device==0xc9 else [])
    assert current == device
    return {'incoming':bytes([0xe0,2,0x14,device]).hex(),
            'originalSoundSetterCalls':sound_calls,'originalSoundGetterResult':authority,
            'systemCurrentDevice':current,'externalImportCalls':calls,
            'bluetoothConfirmed':authority==32}


def bt_notification(device, initially_active=False):
    bt = Original('btNeoP.exe')
    obj,state,cache,queue,secondary = 0x720000,0x728000,0x730000,0x738000,0x740000
    bt.word(obj+0x10,state);bt.word(state+0x2ccc,cache)
    bt.word(state+0x2cd0,queue);bt.word(state+0x2ce0,secondary)
    # Call state is explicitly idle; no paired/streaming state is fabricated.
    bt.u.mem_write(state+0xd1c,b'\xff')
    # Initial flag starts zero. For the transition case, establish active mode
    # by executing the ORIGINAL notification first, never by writing flag 1.
    packet=bytes([0xe0,2,0x14,device]);bt.u.mem_write(0x710000,packet)
    outputs=[];helpers=[]
    for address in (0x5c32c,0x5c33c,0x5c1cc,0x5c1bc,0x5c72c,0x12e20,0x12f70,0x5c28c,0x5f4c4,
                    0x82c78,0x82d34,0x8ef90):
        def helper(a,address=address): helpers.append(hex(address)); return 0
        bt.hooks[address]=helper
    bt.hooks[0x5c640]=lambda a:bt.u.mem_write(a[0],bytes([a[1]&255])*a[2])
    bt.hooks[0x5c810]=lambda a:bt.u.mem_write(a[0],bytes(bt.u.mem_read(a[1],a[2])))
    def strlen(a):
        n=0
        while bytes(bt.u.mem_read(a[0]+n,1))!=b'\0':n+=1
        return n
    bt.hooks[0x5c830]=strlen
    def queue_submit(a):
        length=struct.unpack('<I',bytes(bt.u.mem_read(a[2]+0x208,4)))[0]
        outputs.append(bytes(bt.u.mem_read(a[2]+4,length)).hex())
    bt.hooks[0x90250]=queue_submit
    recent=[];route_functions=[]
    def history(u,address,size,user):
        if address in (0x7b344,0x7970c,0x78b04,0x797ac,0x66734,0x6cd80):
            route_functions.append(hex(address))
        recent.append(hex(address))
        if len(recent)>12:recent.pop(0)
    bt.u.hook_add(UC_HOOK_CODE,history)
    try:
        if initially_active:
            bt.u.mem_write(0x710000,bytes([0xe0,2,0x14,0xc9]))
            bt.run(0x7b344,obj,0x14,0x710000)
            assert bytes(bt.u.mem_read(cache+0x2408,1)) == b'\x01'
            outputs.clear();route_functions.clear();helpers.clear()
            bt.u.mem_write(0x710000,packet)
        bt.run(0x7b344,obj,0x14,0x710000)
    except Exception as error:
        raise RuntimeError({'device':device,'pc':hex(bt.u.reg_read(UC_ARM_REG_PC)),
                            'lr':hex(bt.u.reg_read(UC_ARM_REG_LR)),'recent':recent}) from error
    active=bytes(bt.u.mem_read(cache+0x2408,1))[0]
    assert active == (1 if device==0xc9 else 0)
    assert ('e00204c9' in outputs) == (device==0xc9)
    return {'incoming':packet.hex(),'initiallyActive':initially_active,
            'activeFlagSetByOriginalHandler':active,'queuedPackets':outputs,
            'executedOriginalFunctions':route_functions,
            'interceptedUIOrModuleCallbacks':sorted(set(helpers))}


if __name__=='__main__':
    report={'LibSystem':[system_notification(0xc9),system_notification(0x71)],
            'btNeo':[bt_notification(0xc9),bt_notification(0x71,True)],
            'originalHashes':{name:hashlib.sha256(next((ROOT/'My Device').rglob(name)).read_bytes()).hexdigest()
                              for name in ('LibSystem.dll','LibSound.dll','btNeoP.exe')},
            'incomingPacketsAreFixture':True,'physicalAudioRoutingVerified':False,
            'directBluetoothAuthorityWrite':False}
    Path(__file__).with_name('original-mode-notification.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))

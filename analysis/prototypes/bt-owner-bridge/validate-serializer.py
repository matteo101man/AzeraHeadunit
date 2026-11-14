"""Run actual module command lookup, varargs queue and formatter before PCM peer."""
from pathlib import Path
import sys,json,struct
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
from validate import Bridge,Peer
from unicorn.arm_const import UC_ARM_REG_PC,UC_ARM_REG_LR,UC_ARM_REG_R0,UC_ARM_REG_R1
cases=[]
for operation,key in ((1,5),(2,6),(3,7),(4,8),(5,4)):
    b=Bridge();a=b.arm;module=0x760000
    del a.hooks[0x88b04]
    a.word(module+8,0);a.word(module+0x84218,0)
    a.hooks[0x88320]=lambda args:0 # Start serial scheduler is the remaining boundary.
    a.u.mem_map(0x80000000,4096)
    def divide(args):
        a.u.reg_write(UC_ARM_REG_R1,args[1]%args[0]);return args[1]//args[0]
    a.hooks[0x800007d8]=divide # CE arithmetic gateway, denominator R0/numerator R1.
    try:assert b.request(operation)==1
    except Exception:
        print('Serializer fault PC/LR/R0:',[hex(a.u.reg_read(r)) for r in (UC_ARM_REG_PC,UC_ARM_REG_LR,UC_ARM_REG_R0)])
        raise
    count=struct.unpack('<I',bytes(a.u.mem_read(module+0x84218,4)))[0];assert count==2
    wire=[]
    for index in range(1,count+1):
        record=bytes(a.u.mem_read(module+index*0x210+4,512)).split(b'\0',1)[0].decode('ascii')
        wire.append(record)
        assert record.startswith('AT*PKEV=')
        k,pressed=map(int,record.split('=',1)[1].split(','));b.peer.command(k,pressed)
    assert wire==[f'AT*PKEV={key},1',f'AT*PKEV={key},0']
    rendered=b.peer.render();assert bool(any(rendered))==(operation==1)
    cases.append({'operation':operation,'original_serialized_commands':wire,'passed':True})
report={'passed':True,'cases':cases,'executed_original':['0x69770','0x88b04','0x88924','0x914ac','0x91500','0x913fc'],
        'remaining_boundaries':['serial scheduler/COM4 transmission is intercepted','CE unsigned divide gateway supplied as arithmetic fixture','PCM peer is generated tones, not real Bluetooth codec/module'],
        'native_ce_serial_verified':False,'physical_audio_verified':False}
(HERE/'serializer-validation.json').write_text(json.dumps(report,indent=2)+'\n');print('5 original module serialization -> simulated PCM cases passed')

from pathlib import Path
import sys,json,struct,hashlib
sys.path.insert(0,str(Path(__file__).resolve().parent))
from execute_request_route import Original, ROOT
from unicorn.arm_const import UC_ARM_REG_R0

def execute(packet):
 a=Original('LibSound.dll');obj=0x720000;a.word(obj+0x18,0x730000);a.word(obj+0x1c,0x730100)
 # Initial sentinel mute represents the untouched, unknown receive cache.
 a.word(obj+0x2c,0xfffffffd);a.u.mem_write(0x710000,packet)
 a.word(0x104038,0x780000);a.hooks[0x780000]=lambda args:0
 a.run(0x101eec,obj,0x710000)
 def value(off):return struct.unpack('<i',bytes(a.u.mem_read(obj+off,4)))[0]
 return {'packet':packet.hex(),'returnEvent':a.u.reg_read(UC_ARM_REG_R0),'volume':value(0x3c),'mute':value(0x2c),'basicKnown':value(0x50),'soundStatus':value(0x38),'flagFields':{hex(x):value(x) for x in (0x20,0x24,0x28,0x30,0x34)},'rawSettings':bytes(a.u.mem_read(0x730000,2)).hex()+':'+bytes(a.u.mem_read(0x730100,4)).hex()}

cases=[]
for value in (0,9,0x49,0x89,0xff):
 r=execute(bytes([0xd0,2,0xb1,value]));assert r['volume']==value&63;assert r['returnEvent']==(13 if value&0xc0==0x40 else 12);cases.append(r)
for value,expected in ((0,-2),(1,-1),(2,-2),(0x99,-3),(3,-3)):
 r=execute(bytes([0xd0,2,0xb2,value]));assert r['mute']==expected;cases.append(r)
payload=bytes([24,1,0xc7,0xfe,2,3,4,5,6,7,8,9]);r=execute(bytes([0xd0,13,0x59])+payload);assert (r['volume'],r['mute'],r['basicKnown'],r['soundStatus'])==(24,-1,1,9);cases.append(r)
result={'passed':True,'method':'Unmodified original LibSound101EEC/receive routines in ARM Unicorn. Only retail debug import intercepted; incoming packets explicit fixtures, not car captures.','originalSHA256':hashlib.sha256(Original('LibSound.dll').path.read_bytes()).hexdigest(),'cases':cases,'safeObserverBounds':{'B1':{'totalBytes':4,'lengthByteMinimum':2},'B2':{'totalBytes':4,'lengthByteMinimum':2},'59':{'totalBytes':15,'lengthByteMinimum':13}},'notes':['Length byte includes function byte; total packet bytes=length+2.','Original59 handler reads payload+B unconditionally; own observer must enforce total15 and length13 before reading.','Muted enum does not mean boolean: cache negative -1/-2/-3. Volume B1 upperbits40 indicates event13, other patterns12.','Original handler does not check device byte; observer must requireD0 explicitly.']}
Path(__file__).with_name('original-sound-receive.json').write_text(json.dumps(result,indent=2));print(json.dumps(result,indent=2))


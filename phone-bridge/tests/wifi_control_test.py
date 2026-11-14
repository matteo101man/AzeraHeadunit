"""Cross-language vectors against the actual firmware command validator."""
from pathlib import Path
import ctypes,hashlib,importlib.util,json,struct,subprocess,time,zlib
ROOT=Path(__file__).resolve().parents[2]
spec=importlib.util.spec_from_file_location('wifi_control',ROOT/'phone-bridge/tools/wifi_control.py')
wire=importlib.util.module_from_spec(spec);spec.loader.exec_module(wire)
out=ROOT/'phone-bridge/tests/build-wifi'/str(time.time_ns());out.mkdir(parents=True)
source=ROOT/'phone-bridge/tests/wifi_command_probe.c'
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
dll=out/'wifi-command.dll'
subprocess.run([str(zig),'cc','-shared','-O1',str(source),'-o',str(dll)],check=True)
lib=ctypes.CDLL(str(dll));lib.Validate.argtypes=[ctypes.c_void_p,ctypes.c_uint];lib.Validate.restype=ctypes.c_int
cases=0
def check(data,expected):
    global cases
    assert bool(lib.Validate(data,len(data)))==expected,(cases,len(data));cases+=1
def changed(data,index,value):
    p=bytearray(data);p[index]=value;struct.pack_into('<I',p,108,zlib.crc32(p[:108]));return bytes(p)
for op in (1,3):check(wire.packet(op,command_id=1),True)
for ssid in (b'a',b's'*32,'Caf\u00e9'.encode()):
    for password in (b'12345678',b'x'*63):check(wire.packet(2,ssid,password,17),True)
valid=wire.packet(2,b'lab',b'fixture-password',42)
for size in range(112):check(valid[:size],False)
check(valid+b'\0',False)
for index in range(112):
    p=bytearray(valid);p[index]^=1;check(bytes(p),False)
for index,value in ((4,2),(5,0),(5,4),(6,0),(6,33),(7,7),(7,64),(12,0),(44,31),(44,127),(43,1),(107,1)):
    check(changed(valid,index,value),False)
for op in (1,3):check(changed(valid,5,op),False)
p=bytearray(valid);p[8:12]=b'\0'*4;struct.pack_into('<I',p,108,zlib.crc32(p[:108]));check(bytes(p),False)
# Native firmware response layouts are independently constructed, then decoded.
p=bytearray(32);p[:8]=b'AZWS\1\4\2\0';p[16:20]=bytes((192,168,1,9));struct.pack_into('<I',p,28,zlib.crc32(p[:28]))
assert wire.status(p)['ipv4']=='192.168.1.9' and wire.status(p)['state']=='online'
p[16]^=1
try:wire.status(p);raise AssertionError('CRC corruption accepted')
except ValueError:pass
p=bytearray(48);p[:9]=b'AZWA\1\3\6\xd8\3';p[12:15]=b'lab';struct.pack_into('<I',p,44,zlib.crc32(p[:44]))
assert wire.access_point(p)==dict(ssid='lab',auth=3,channel=6,rssi=-40)
files=[source,ROOT/'phone-bridge/shared/wifi_control.h',ROOT/'phone-bridge/shared/bridge_protocol.h',ROOT/'phone-bridge/tools/wifi_control.py',Path(__file__)]
report=dict(passed=True,commandCases=cases,responseCases=3,sourceSHA256={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in files},scope='Production command parser compiled as host DLL and Python codec; ESP radio, scheduler, CE integration and physical USB are not exercised')
(out/'validation.json').write_text(json.dumps(report,indent=2)+'\n')
(out.parent/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

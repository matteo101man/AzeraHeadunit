"""Run the unchanged Foundation iPhone sender against the actual C receiver.
This proves wire/state/streaming compatibility, not UIKit signing or BLE radio.
"""
from pathlib import Path
import ctypes, hashlib, json, struct, subprocess, threading, zlib
ROOT=Path(__file__).resolve().parents[2]
BUILD=Path('D:/AzeraEmulators/swift-tests');BUILD.mkdir(parents=True,exist_ok=True)
SWIFT='/opt/vphone/toolchains/swift-6.4.1-RELEASE-ubuntu24.04/usr/bin/swiftc'
def wsl_path(p):
    p=p.resolve();return '/mnt/'+p.drive[0].lower()+'/'+p.as_posix()[3:]
(BUILD/'main.swift').write_bytes((ROOT/'phone-bridge/tests/swift_sender_main.swift').read_bytes())
exe=BUILD/'swift-file-sender'
subprocess.run(['wsl','-d','VPhoneLab','--exec',SWIFT,'-swift-version','5',
                wsl_path(ROOT/'phone-bridge/iphone/AzeraFileSender.swift'),
                wsl_path(ROOT/'phone-bridge/iphone/AzeraBridgeWire.swift'),
                wsl_path(ROOT/'phone-bridge/tests/swift_wire_vectors.swift'),
                wsl_path(BUILD/'main.swift'),'-o',wsl_path(exe)],check=True,timeout=120)
vectors=subprocess.run(['wsl','-d','VPhoneLab','--exec',wsl_path(exe),'wire-tests'],check=True,capture_output=True,text=True,timeout=30)
assert 'PASS Swift wire:' in vectors.stdout
library=BUILD/'receiver.dll'
subprocess.run([str(ROOT/'analysis/collector-tools/ziglang/zig.exe'),'cc','-shared','-O2',
                str(ROOT/'phone-bridge/tests/file_receiver_dll.c'),'-o',str(library)],check=True)
lib=ctypes.CDLL(str(library));lib.AFSend.argtypes=[ctypes.c_char_p,ctypes.c_uint,ctypes.c_void_p]
lib.AFFrame.argtypes=[ctypes.c_void_p,ctypes.c_void_p]
lib.AFBytes.restype=ctypes.c_void_p
cases=[]
for label,content,tamper in [('binary64k',bytes(range(256))*256,False),('empty',b'',False),('corrupt',bytes(range(130)),True)]:
    source=BUILD/'sample.bin';source.write_bytes(content);lib.AFReset()
    process=subprocess.Popen(['wsl','-d','VPhoneLab','--exec',wsl_path(exe),wsl_path(source)],
                             stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,bufsize=1)
    timeout=threading.Timer(60,process.kill);timeout.start();count=0;changed=False;duplicate=False
    try:
        for line in process.stdout:
            message=line.strip();assert message.startswith('AZF1 '),message
            if tamper and message.startswith('AZF1 D ') and not changed:
                message=message[:-1]+('0' if message[-1]!='0' else '1');changed=True
            out=ctypes.create_string_buffer(193);data=message.encode('ascii')
            length=lib.AFSend(data,len(data),out);assert length==24
            reply=out.value.decode('ascii');process.stdin.write(reply+'\n');process.stdin.flush();count+=1
            if message.startswith('AZF1 D ') and not duplicate:
                process.stdin.write(reply+'\n');process.stdin.flush();duplicate=True
        result=process.wait(timeout=5);error=process.stderr.read()
        assert result==(2 if tamper else 0),(label,result,error)
        assert bool(lib.AFCommitted())== (not tamper)
        if not tamper:assert ctypes.string_at(lib.AFBytes(),lib.AFSize())==content
        cases.append({'case':label,'messages':count,'exitCode':result,'duplicateAckInjected':duplicate})
    finally:
        timeout.cancel()
        if process.poll() is None:process.kill();process.wait()
for content in (bytes(range(256))*16,b''):
    source=BUILD/'sample.bin';source.write_bytes(content);lib.AFReset()
    process=subprocess.Popen(['wsl','-d','VPhoneLab','--exec',wsl_path(exe),wsl_path(source),'framed'],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,bufsize=1)
    timeout=threading.Timer(60,process.kill);timeout.start();sequence=65530;frames=0;messages=0
    try:
        for line in process.stdout:
            frame=bytes.fromhex(line.strip());assert len(frame)==20
            buffer=ctypes.create_string_buffer(frame);out=ctypes.create_string_buffer(193)
            length=lib.AFFrame(buffer,out);assert length in (0,24),length;frames+=1
            if length:
                messages+=1;data=out.value
                for offset in range(0,len(data),8):
                    part=data[offset:offset+8];flags=(1 if not offset else 0)|(2 if offset+len(part)==len(data) else 0)
                    header=bytes([65,90,1,3])+struct.pack('<HBB',sequence,len(part),flags)+part.ljust(8,b'\0');sequence=(sequence+1)&65535
                    reply=header+struct.pack('<I',zlib.crc32(header))
                    process.stdin.write(reply.hex().upper()+'\n');process.stdin.flush()
                    if not (data.startswith(b'AZF1 R ') and flags&2):
                        process.stdin.write(reply.hex().upper()+'\n');process.stdin.flush()
        result=process.wait(timeout=5);error=process.stderr.read();assert result==0,(result,error)
        assert lib.AFCommitted() and ctypes.string_at(lib.AFBytes(),lib.AFSize())==content
        cases.append({'case':'framed-'+str(len(content)),'frames':frames,'messages':messages,'duplicateReplyFrames':True,'exitCode':result})
    finally:
        timeout.cancel()
        if process.poll() is None:process.kill();process.wait()
report={'passed':True,'cases':cases,'senderSHA256':hashlib.sha256((ROOT/'phone-bridge/iphone/AzeraFileSender.swift').read_bytes()).hexdigest(),
        'wireSHA256':hashlib.sha256((ROOT/'phone-bridge/iphone/AzeraBridgeWire.swift').read_bytes()).hexdigest(),
        'wireVectors':vectors.stdout.strip(),
        'producerSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
        'harnessSHA256':{name:hashlib.sha256((ROOT/'phone-bridge/tests'/name).read_bytes()).hexdigest() for name in ('swift_sender_main.swift','swift_wire_vectors.swift','file_receiver_dll.c')},
        'receiverSHA256':hashlib.sha256((ROOT/'phone-bridge/shared/file_transfer.h').read_bytes()).hexdigest(),
        'scope':'Actual shared iPhone Foundation sender, production frame encoder and reply assembler executed in WSL against production C receiver, including 20-byte frames in both directions; transport pipes and filesystem callbacks are fixtures',
        'UIKitBuilt':False,'physicalBLETested':False}
(BUILD/'interop.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

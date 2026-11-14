"""Run the Android companion's actual Java sender against production C receiver."""
from pathlib import Path
import ctypes,hashlib,json,subprocess,threading,struct,zlib
ROOT=Path(__file__).resolve().parents[2]
BUILD=Path('D:/AzeraEmulators/java-tests');BUILD.mkdir(parents=True,exist_ok=True)
JDK=Path('C:/Program Files/Microsoft/jdk-21.0.12.101-hotspot/bin')
source=ROOT/'phone-bridge/android/src/local/azera/bridge/FileSender.java'
wire=source.parent/'BridgeWire.java'
subprocess.run([str(JDK/'javac.exe'),'--release','11','-d',str(BUILD),str(source),str(wire),str(ROOT/'phone-bridge/tests/JavaSenderMain.java')],check=True)
library=BUILD/'receiver.dll'
subprocess.run([str(ROOT/'analysis/collector-tools/ziglang/zig.exe'),'cc','-shared','-O2',str(ROOT/'phone-bridge/tests/file_receiver_dll.c'),'-o',str(library)],check=True)
lib=ctypes.CDLL(str(library));lib.AFSend.argtypes=[ctypes.c_char_p,ctypes.c_uint,ctypes.c_void_p];lib.AFBytes.restype=ctypes.c_void_p
lib.AFFrame.argtypes=[ctypes.c_void_p,ctypes.c_void_p]
cases=[]
for label,content,tamper in [('binary64k',bytes(range(256))*256,False),('empty',b'',False),('corrupt',bytes(range(130)),True)]:
    file=BUILD/'sample.bin';file.write_bytes(content);lib.AFReset()
    process=subprocess.Popen([str(JDK/'java.exe'),'-cp',str(BUILD),'JavaSenderMain',str(file)],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,bufsize=1)
    timeout=threading.Timer(60,process.kill);timeout.start();count=0;changed=False;duplicate=False
    try:
        for line in process.stdout:
            message=line.strip();assert message.startswith('AZF1 '),message
            if tamper and message.startswith('AZF1 D ') and not changed:
                message=message[:-1]+('0' if message[-1]!='0' else '1');changed=True
            out=ctypes.create_string_buffer(193);data=message.encode('ascii');assert lib.AFSend(data,len(data),out)==24
            reply=out.value.decode('ascii');process.stdin.write(reply+'\n');process.stdin.flush();count+=1
            if message.startswith('AZF1 D ') and not duplicate:process.stdin.write(reply+'\n');process.stdin.flush();duplicate=True
        result=process.wait(timeout=5);error=process.stderr.read();assert result==(2 if tamper else 0),(label,result,error)
        assert bool(lib.AFCommitted())==(not tamper)
        if not tamper:assert ctypes.string_at(lib.AFBytes(),lib.AFSize())==content
        cases.append({'case':label,'messages':count,'exitCode':result,'duplicateAckInjected':duplicate})
    finally:
        timeout.cancel()
        if process.poll() is None:process.kill();process.wait()
report={'passed':True,'cases':cases,'senderSHA256':hashlib.sha256(source.read_bytes()).hexdigest(),
        'receiverSHA256':hashlib.sha256((ROOT/'phone-bridge/shared/file_transfer.h').read_bytes()).hexdigest(),
        'scope':'Production Android Java sender on JVM against production C receiver; pipes and storage callbacks are fixtures',
        'AndroidActivityBuilt':False,'physicalBLETested':False}
for content in (bytes(range(256))*16,b''):
    file=BUILD/'sample.bin';file.write_bytes(content);lib.AFReset()
    process=subprocess.Popen([str(JDK/'java.exe'),'-cp',str(BUILD),'JavaSenderMain',str(file),'framed'],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,bufsize=1)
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
        result=process.wait(timeout=5);error=process.stderr.read();assert result==0,(result,error)
        assert lib.AFCommitted() and ctypes.string_at(lib.AFBytes(),lib.AFSize())==content
        cases.append({'case':'framed-'+str(len(content)),'frames':frames,'messages':messages,'exitCode':result})
    finally:
        timeout.cancel()
        if process.poll() is None:process.kill();process.wait()
report['wireSHA256']=hashlib.sha256(wire.read_bytes()).hexdigest()
(BUILD/'interop.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

"""Production CE agent ARM code over real localhost TCP.
CE OS, consent, entropy and GDI are explicit fixtures; no physical USB claim.
"""
from pathlib import Path
import hmac,json,secrets,select,socket,struct,sys,threading
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
from channel import Channel
from client import Client
from elftools.elf.elffile import ELFFile

def run(wrong_key=False,abrupt=False):
 listener=socket.socket();listener.bind(('127.0.0.1',0));listener.listen(1);listener.settimeout(10);port=listener.getsockname()[1]
 key=secrets.token_bytes(32);profile=b'AZPC0001'+bytes([127,0,0,1])+struct.pack('>H',port)+key
 results={};errors=[];wire={}
 class TraceSocket:
  def __init__(self,s):self.s=s
  def settimeout(self,n):self.s.settimeout(n)
  def recv(self,n):
   b=self.s.recv(n);wire['hello']=wire.get('hello',b'')+b;return b
  def sendall(self,b):wire['reply']=b;self.s.sendall(b)
  def close(self):self.s.close()
 def pc():
  try:
   sock,_=listener.accept()
   with sock:
    try:client=Client(Channel(TraceSocket(sock),secrets.token_bytes(32) if wrong_key else key))
    except (ValueError,ConnectionError):
     if wrong_key:results['rejected']=True;return
     raise
    w,h,pixels=client.capture();assert (w,h)==(800,480) and pixels==b'\x1f\x00'*(w*h)
    client.key(True,65);client.pointer(1,100,120)
    if abrupt:sock.shutdown(socket.SHUT_RDWR)
    else:client.key(False,65);client.pointer(2,100,120);client.close()
    results.update(authenticated=True,desktopBytes=len(pixels))
  except Exception as e:errors.append(repr(e))
  finally:listener.close()
 thread=threading.Thread(target=pc,daemon=True);thread.start()
 pe=pefile.PE(str(HERE/'build/agent/AzeraPC.exe'));u=Uc(UC_ARCH_ARM,UC_MODE_ARM);image=pe.get_memory_mapped_image();u.mem_map(0x10000,0x400000);u.mem_write(0x10000,image);u.mem_map(0x500000,0x10000);u.mem_map(0x700000,0x200000);u.mem_map(0x4000000,0x100000)
 stubs={};reverse={};events=[];trace=[];owned=socket.socket();owned.settimeout(10);file_open=False;consent=0;exited=None;dib=0
 def stub(name):
  if name not in reverse:
   address=0x500000+len(reverse)*4;reverse[name]=address;stubs[address]=name
  return reverse[name]
 for d in pe.DIRECTORY_ENTRY_IMPORT:
  for i in d.imports:u.mem_write(i.address,struct.pack('<I',stub(i.name.decode())))
 debug={}
 with (HERE/'build/agent/build/collector.elf').open('rb') as f:
  elf=ELFFile(f);symbols={s.name:s['st_value'] for s in elf.get_section_by_name('.symtab').iter_symbols()}
 def handshake_debug(uc,address,size,data):
  k=bytes(u.mem_read(u.reg_read(UC_ARM_REG_R1),32));t=bytes(u.mem_read(u.reg_read(UC_ARM_REG_R2),72));p=bytes(u.mem_read(u.reg_read(UC_ARM_REG_R3),64))
  debug.update(keyMatches=k==key,proofMatches=hmac.compare_digest(p,hmac.digest(k,t+b'P','sha512')),magicMatches=t[:8]==b'AZPC0001')
  debug.update(helloMatches=t[:40]==wire.get('hello'),nonceMatches=t[40:]==wire.get('reply',b'')[:32],proofBytesMatch=p==wire.get('reply',b'')[32:])
 u.hook_add(UC_HOOK_CODE,handshake_debug,begin=symbols['azpc_channel_begin'],end=symbols['azpc_channel_begin'])
 def get32(p):return struct.unpack('<I',u.mem_read(p,4))[0]
 def put32(p,n):u.mem_write(p,struct.pack('<I',n&0xffffffff))
 def wide(p):
  data=bytearray()
  for i in range(260):
   b=bytes(u.mem_read(p+i*2,2))
   if b==b'\0\0':break
   data.extend(b)
  return data.decode('utf-16le')
 def hook(uc,address,_size,_data):
  nonlocal file_open,consent,exited,dib
  if address not in stubs:return
  name=stubs[address];trace.append(name);args=[u.reg_read(r) for r in [UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]]+[get32(u.reg_read(UC_ARM_REG_SP)+i*4) for i in range(8)]
  a,b,c,d=args[:4];r=1
  if name=='GetModuleFileNameW':
   path='\\DiskB\\AzeraPC.exe';u.mem_write(b,(path+'\0').encode('utf-16le'));r=len(path)
  elif name=='CreateFileW':assert wide(a)=='\\DiskB\\AzeraPC.pair';file_open=True;r=77
  elif name=='ReadFile':assert a==77 and file_open;u.mem_write(b,profile);put32(d,len(profile))
  elif name=='CloseHandle':assert a==77 and file_open;file_open=False
  elif name=='MessageBoxW':consent+=1;r=6 if consent==1 else 1
  elif name=='CryptAcquireContextW':put32(a,22)
  elif name=='CryptGenRandom':u.mem_write(c,secrets.token_bytes(b))
  elif name=='CryptReleaseContext':pass
  elif name=='LoadLibraryW':assert wide(a)=='ws2.dll';r=9
  elif name=='GetProcAddressW':r=stub(wide(b))
  elif name=='WSAStartup':r=0
  elif name=='socket':r=100
  elif name=='setsockopt':r=0
  elif name=='connect':
   addr=bytes(u.mem_read(b,16));assert addr[4:8]==bytes([127,0,0,1]);owned.connect(('127.0.0.1',int.from_bytes(addr[2:4],'big')));r=-1
  elif name=='ioctlsocket':assert b==0x8004667e;r=0
  elif name=='WSAGetLastError':r=10035
  elif name=='select':
   _read,writable,failed=select.select([],[owned],[owned],5);put32(c,int(bool(writable)));put32(d,int(bool(failed)));r=len(writable)+len(failed)
  elif name=='getsockopt':put32(d,owned.getsockopt(socket.SOL_SOCKET,socket.SO_ERROR));put32(args[4],4);r=0
  elif name=='send':r=owned.send(bytes(u.mem_read(b,min(c,37))))
  elif name=='recv':
   data=owned.recv(min(c,61));u.mem_write(b,data or b'\0');r=len(data)
  elif name=='closesocket':owned.close();r=0
  elif name=='WSACleanup':r=0
  elif name=='FreeLibrary':pass
  elif name=='GetSystemMetrics':r=800 if a==0 else 480
  elif name=='GetDC':r=31
  elif name=='CreateCompatibleDC':r=32
  elif name=='CreateDIBSection':put32(d,0x700000);r=33;dib+=1
  elif name=='SelectObject':r=34
  elif name=='BitBlt':u.mem_write(0x700000,b'\x1f\x00'*(800*480))
  elif name in ('DeleteDC','DeleteObject','ReleaseDC'):pass
  elif name=='keybd_event':events.append(('key',a,c))
  elif name=='mouse_event':events.append(('mouse',a,b,c))
  elif name=='GetLastError':r=0
  elif name=='ExitThread':exited=a;u.emu_stop();return
  elif name=='Sleep':raise AssertionError('Unexpected retained cleanup')
  else:raise AssertionError('Unexpected OS API '+name)
  u.reg_write(UC_ARM_REG_R0,r&0xffffffff);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
 u.hook_add(UC_HOOK_CODE,hook,begin=0x500000,end=0x50ffff)
 u.reg_write(UC_ARM_REG_SP,0x40ff000);u.reg_write(UC_ARM_REG_LR,0x50fff0)
 try:u.emu_start(0x10000+pe.OPTIONAL_HEADER.AddressOfEntryPoint,0x50fff0,count=200000000)
 finally:owned.close()
 thread.join(10);assert not errors and not thread.is_alive(),(errors,exited,trace[-20:],results,debug)
 if wrong_key:assert exited==1 and results.get('rejected') and not dib and not events
 else:
  assert exited==(1 if abrupt else 0) and results['authenticated'] and dib==1
  assert ('key',65,0) in events and ('key',65,2) in events and any(e[:2]==('mouse',2) for e in events) and any(e[:2]==('mouse',4) for e in events)
 assert not file_open
 return dict(wrongKey=wrong_key,abruptDisconnect=abrupt,exit=exited,events=len(events),**results)
cases=[run(),run(wrong_key=True),run(abrupt=True)]
report=dict(passed=True,productionAgentARMExecuted=True,realTCP=True,partialSocketReadsAndWrites=True,wrongKeyDeniedBeforePrivilegedOperations=True,heldInputReleasedOnConnectionLoss=True,cases=cases,nativeOSBoundaryMocked=True,originalROMTCPTested=False,physicalUSBTested=False)
out=HERE/'build/agent/tcp-validation.json';out.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

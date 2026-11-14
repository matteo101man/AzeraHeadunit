"""Bounded virtual USB wire between netsim BLE and a private original-ROM peer.
No file-transfer receiver lives here. Only the CE application's replies can
confirm a saved file. Per-record CRC/epoch/serial gates reject partial/stale I/O.
"""
import collections,hashlib,os,secrets,struct,time,zlib
from pathlib import Path

def record(magic,*values):
    body=struct.pack('<4s'+'I'*len(values),magic,*values)
    return body+struct.pack('<I',zlib.crc32(body))
def valid(data,magic,size):
    return len(data)==size and data[:4]==magic and zlib.crc32(data[:-4])==int.from_bytes(data[-4:],'little')
def frame_valid(f):
    return len(f)==20 and f[:3]==b'AZ\x01' and 1<=f[3]<=4 and f[6]<=8 and not(f[7]&~3) and (f[6] or f[7]==3) and not any(f[8+f[6]:16]) and zlib.crc32(f[:16])==int.from_bytes(f[16:],'little')

class NativeCEBackend:
    def __init__(self,share):
        self.share=Path(share).resolve()
        assert self.share.is_dir() and (self.share/'ce-session.json').is_file(),'Expected a private CE relay session'
        self.wire=self.share/'Relay';self.wire.mkdir(exist_ok=True)
        self.epoch=secrets.randbelow(0xfffffffd)+1;self.next_serial=1;self.epoch_first=1
        self.counter=0;self.ready=False;self.pending=collections.deque();self.queued=[];self.queued_at=0;self.last_pulse=0
        self.acked_output=0;self.acked_wire=None;self.offered=None;self.last_trace=0
        self.in_text=bytearray();self.out_text=bytearray();self.names={};self.next_in=None;self.next_out=None
        self.pulse(force=True)
    def read(self,path):
        try:return path.read_bytes()
        except (FileNotFoundError,PermissionError):return b''
    def write(self,path,data):
        assert path.parent==self.wire
        temporary=path.with_name(path.name+'.pending')
        temporary.write_bytes(data)
        for attempt in range(10):
            try:os.replace(temporary,path);return
            except PermissionError:
                if attempt==9:raise
                time.sleep(.005)
    def reset(self):
        self.epoch=(self.epoch+1)&0xffffffff or 1;self.ready=False;self.epoch_first=self.next_serial
        for serial,count,seq in self.pending:
            for suffix in ('.azpkt','.azack'):
                path=self.wire/f'p2c-{serial:08X}{suffix}'
                try:path.unlink()
                except FileNotFoundError:pass
        self.pending.clear();self.queued.clear();self.offered=None;self.acked_output=0;self.acked_wire=None;self.last_trace=0
        self.in_text.clear();self.out_text.clear();self.names.clear();self.next_in=self.next_out=None
        self.pulse(force=True)
    def set_ready(self,value):self.ready=value;self.pulse(force=True)
    def pulse(self,force=False):
        now=time.monotonic()
        if not force and now-self.last_pulse<.25:return
        self.counter=(self.counter+1)&0xffffffff or 1
        self.write(self.wire/'phone-link.azctl',record(b'AZL1',self.epoch,int(self.ready),self.counter,self.epoch_first))
        self.last_pulse=now
    def poll(self):
        while self.pending:
            serial,count,sequence=self.pending[0];path=self.wire/f'p2c-{serial:08X}.azack'
            data=self.read(path)
            if not valid(data,b'AZA1',20):break
            epoch,got,seq=struct.unpack('<III',data[4:16]);assert (epoch,got,seq)==(self.epoch,serial,sequence)
            self.pending.popleft()
            for suffix in ('.azack','.azpkt'):
                try:(self.wire/f'p2c-{serial:08X}{suffix}').unlink()
                except FileNotFoundError:pass
        if self.queued and time.monotonic()-self.queued_at>=.05:self.flush()
        self.pulse()
    def flush(self):
        if not self.queued:return
        assert self.next_serial<0xffffffff,'Relay serial exhausted'
        serial=self.next_serial;self.next_serial+=1
        payload=b''.join(self.queued)
        body=struct.pack('<4sIII',b'AZB1',self.epoch,serial,len(payload))+payload
        self.write(self.wire/f'p2c-{serial:08X}.azpkt',body+struct.pack('<I',zlib.crc32(body)))
        self.pending.append((serial,len(self.queued),int.from_bytes(self.queued[-1][4:6],'little')))
        self.queued.clear()
    def put(self,frame):
        assert self.ready and frame_valid(frame)
        self.poll()
        if sum(count for _,count,_ in self.pending)+len(self.queued)>=32:return False
        if not self.queued:self.queued_at=time.monotonic()
        self.queued.append(frame)
        if len(self.queued)>=24 or frame[7]&2:self.flush()
        text=self.trace(frame,True)
        if text and text.startswith('AZF1 B '):
            parts=text.split(' ',5)
            if len(parts)==6:self.names[parts[2]]=(parts[5],int(parts[3],16))
        return True
    def peek(self):
        data=self.read(self.wire/'c2p.azpkt')
        if not valid(data,b'AZR1',40):return bytes(20),None
        epoch,serial,length=struct.unpack('<III',data[4:16]);frame=data[16:36]
        if epoch!=self.epoch or serial==self.acked_output:return bytes(20),None
        assert serial and length==20 and frame_valid(frame)
        if self.offered is not None:assert self.offered==(serial,frame),'CE advanced before phone acknowledgement'
        self.offered=(serial,frame);receipt=None
        if self.last_trace!=serial:
            self.last_trace=serial;text=self.trace(frame,False)
            if text:
                parts=text.split(' ')
                if len(parts)==4 and parts[:2]==['AZF1','R'] and parts[3]=='00000000':
                    assert parts[2] in self.names,'CE success without a corresponding phone Begin'
                    name,size=self.names[parts[2]];inbox=(self.share/'GMarketInbox').resolve();file=(inbox/name).resolve()
                    assert file.parent==inbox and file.is_file() and file.stat().st_size==size
                    digest=hashlib.sha256()
                    with file.open('rb') as stream:
                        for block in iter(lambda:stream.read(65536),b''):digest.update(block)
                    receipt={'size':size,'sha256':digest.hexdigest(),'time':time.time(),'ceFile':str(file),'transferId':parts[2]}
        return frame,receipt
    def ack(self,sequence):
        if self.offered is None:return sequence==self.acked_wire
        serial,frame=self.offered
        if int.from_bytes(frame[4:6],'little')!=sequence:return False
        self.write(self.wire/'c2p.azack',record(b'AZA1',self.epoch,serial,sequence))
        self.acked_output=serial;self.acked_wire=sequence;self.offered=None
        return True
    def trace(self,f,incoming):
        # Audit only; never generates or substitutes an application reply.
        buffer=self.in_text if incoming else self.out_text
        seq=int.from_bytes(f[4:6],'little');expected=self.next_in if incoming else self.next_out
        if f[7]&1:buffer.clear();expected=seq
        assert expected==seq and len(buffer)+f[6]<=192
        buffer.extend(f[8:8+f[6]])
        if incoming:self.next_in=(seq+1)&65535
        else:self.next_out=(seq+1)&65535
        if f[7]&2:return buffer.decode('ascii')
        return None

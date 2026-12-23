"""Run the actual ARM driver through the screen-capture probe (mode 4) with a
simulated iPhone that replays real quicktime_video_hack packet captures.
Never accesses USB hardware."""
from pathlib import Path
import sys,struct,json,hashlib
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'analysis/collector-tools'))
import pefile
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn.arm_const import UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR,UC_ARM_REG_PC
REGS=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]
def mux_tcp(seq,ack,flags,data,muxseq):
    tcp=struct.pack('>HHIIBBHHH',62078,1,seq,ack,80,flags,256,0,0)+data
    return struct.pack('>II',6,16+len(tcp))+struct.pack('>IHH',0xfeedface,muxseq,0)+tcp
QUERY_XML=b'<?xml version="1.0"?><plist version="1.0"><dict><key>Request</key><string>QueryType</string><key>Type</key><string>com.apple.mobile.lockdown</string></dict></plist>'
START_XML=b'<?xml version="1.0"?><plist version="1.0"><dict><key>EnableSessionSSL</key><true/><key>Request</key><string>StartSession</string><key>SessionID</key><string>TEST</string></dict></plist>'
PATH=ROOT/'iphone-usb/dist/AzeraIPhone.dll'
FIX=ROOT/'iphone-usb/tests/fixtures/qvh'
REPORT=(ROOT/'iphone-usb/evidence/car-after-setup-fix/AzeraIPhone-report.bin').read_bytes()
DEVICE4=REPORT[88:106]
CONFIGS4=[REPORT[336+i*4096:336+i*4096+struct.unpack_from('<I',REPORT,304+i*4)[0]] for i in range(4)]
# Expected hidden configuration: measured config 3 plus a FF/2A/FF interface.
QT_IFACE=bytes.fromhex('090402000 2ff2aff00'.replace(' ',''))+bytes.fromhex('0705860200020007050502000200')
def make_config5(eps=QT_IFACE):
    c=bytearray(CONFIGS4[2]+eps);c[2:4]=struct.pack('<H',len(c));c[4]=3;c[5]=5;return bytes(c)
CONFIG5=make_config5()
DEVICE5=DEVICE4[:17]+b'\x05'
def frame(name):
    b=(FIX/name).read_bytes()
    return b if struct.unpack_from('<I',b)[0]==len(b) else struct.pack('<I',len(b)+4)+b
MIRROR_SIZE=None
class Phone:
    """Scripted device side: next messages are released by host replies."""
    def __init__(self,case):
        self.case=case;self.queue=[];self.writes=[];self.feeds_sent=0;self.stopped=False
        if case not in ('silent','qt_silent_cycle'):self.queue.append(struct.pack('<II',16,0x70696e67)+struct.pack('<Q',0x0000000100000000))
    def host(self,b):
        self.writes.append(b)
        if len(b)<8:return
        magic=struct.unpack_from('<I',b,4)[0]
        if magic==0x70696e67:self.queue.append(frame('cwpa-request1'))
        elif magic==0x6173796e:
            t=struct.unpack_from('<I',b,16)[0]
            if t==0x68706131:self.queue.append(frame('afmt-request'))
            elif t==0x6e656564 and self.feeds_sent<(3 if self.case!='bigframes' else 2):
                self.feeds_sent+=1;f=frame('asyn-feed' if self.feeds_sent==1 else 'asyn-feed-nofdsc')
                if self.case=='coalesced' and self.feeds_sent==2:f=f+frame('asyn-eat')
                if self.case=='resync' and self.feeds_sent==2:f=bytes(range(1,38))+f   # 2.0.18: lost-packet debris before a frame
                if self.case=='resync_noise' and self.feeds_sent==2:f=struct.pack('<II',999999999,0x6173796e)+f   # a bad frame header, then a whole frame
                self.queue.append(f)
            elif t==0x68706430:self.queue+= [frame('stop-request'),frame('asyn-rels'),frame('asyn-rels')]
        elif magic==0x72706c79:
            corr=struct.unpack_from('<Q',b,8)[0]
            if corr==0x113573de0:pass
            elif corr==0x113229d80:self.queue.append(frame('cvrp-request'))
            elif corr==0x1135659d0:self.queue.append(frame('clok-request'))
            elif corr==0x113584970:self.queue.append(frame('time-request1'))
class VM:
    def __init__(self,phase,case='good'):
        self.phase=phase;self.case=case;self.tick=100;self.worker=0;self.shims={};self.calls=[];self.vendor=[]
        self.aborted=False;self.pending=None;self.launched=False;self.captured=None;self.notify=None;self.phone=Phone(case)
        self.server_seq=101;self.tls_bytes=b'';self.query_sent=False;self.mux_writes=[];self.files={};self.write_path='';self.late_complete=False;self.read_requests=[];self.readbuf=b'';self.mux_rx=[];self.hostfile=None;self.hostpath=''
        self.p=pefile.PE(str(PATH));self.u=Uc(UC_ARCH_ARM,UC_MODE_ARM);data=self.p.get_memory_mapped_image()
        self.u.mem_map(0x10000,(len(data)+4095)&~4095);self.u.mem_write(0x10000,data)
        self.u.mem_map(0x500000,0x10000);self.u.mem_map(0x700000,0x200000);self.u.mem_map(0x1000000,0x400000)
        for d in self.p.DIRECTORY_ENTRY_IMPORT:
            for i in d.imports:
                a=0x500000+4*len(self.shims);self.shims[a]=i.name.decode();self.put(i.address,a)
        self.table=0x710000;self.settings=0x711000;self.accept=0x712000;self.info=0x713000;self.native=0x715000;self.mail=0x730000;self.mirror=0x1000000
        self.put(self.table,172)
        for index,name in {3:'register',4:'unregister',7:'find',13:'info',14:'vendor',17:'descriptor',23:'openpipe',26:'closepipe',29:'bulk',32:'complete',33:'status',35:'abort',36:'close'}.items():
            a=0x501000+index*4;self.shims[a]=name;self.put(self.table+index*4,a)
        self.u.mem_write(self.settings,struct.pack('<10I',40,0x05ac,0x12a8,*([0xffffffff]*7)))
        self.u.hook_add(UC_HOOK_CODE,self.hook,begin=0x500000,end=0x50ffff)
        self.call(0x10000+self.p.OPTIONAL_HEADER.AddressOfEntryPoint,[0x10000,1,0])
        self.enumerate(phase)
    def enumerate(self,phase):
        """phase 4: normal phone, HCD default config 1. phase 5: capture config 5 active."""
        self.phase=phase;self.device=DEVICE4 if phase==4 else DEVICE5
        self.configs=CONFIGS4 if phase==4 else CONFIGS4+[CONFIG5 if self.case!='bad_cache' else CONFIG5]
        self.active=1 if self.case=='inactive' else 3 if phase==4 else 5
        active=self.configs[self.active-1]
        self.u.mem_write(self.info,struct.pack('<I',32)+self.device+b'\0\0'+struct.pack('<II',0,0x714000))
        self.u.mem_write(0x714000,struct.pack('<I',28)+active[:9]+b'\0'*15)
    def put(self,a,v):self.u.mem_write(a,struct.pack('<I',v&0xffffffff))
    def get(self,a):return struct.unpack('<I',self.u.mem_read(a,4))[0]
    def call(self,address,args):
        sp=0x8ff000
        for i,r in enumerate(REGS):self.u.reg_write(r,args[i] if i<len(args) else 0)
        for i,v in enumerate(args[4:]):self.put(sp+i*4,v)
        self.u.reg_write(UC_ARM_REG_SP,sp);self.u.reg_write(UC_ARM_REG_LR,0x50fff0)
        self.u.emu_start(address,0,count=60000000)
        assert self.u.reg_read(UC_ARM_REG_PC)==0x50fff0,('instruction limit',self.tick,self.read_requests[-24:],self.calls[-16:],getattr(self,'hcd2_hang_log',[])[-5:],len(getattr(self,'hcd2_cur',b'')),len(self.phone.queue))
        return self.u.reg_read(UC_ARM_REG_R0)
    def iface(self,number):
        d=self.configs[self.active-1];at=0
        while at<len(d):
            if d[at+1]==4 and d[at+2]==number and d[at+3]==0:return d[at:at+9]
            at+=d[at]
        return None
    def hook(self,u,a,size,ctx):
        if a==0x50fff0:u.emu_stop();return
        name=self.shims[a];v=[u.reg_read(r) for r in REGS]+list(struct.unpack('<6I',u.mem_read(u.reg_read(UC_ARM_REG_SP),24)));ret=1
        self.calls.append(name)
        if name=='GetTickCount':ret=self.tick
        elif name=='CryptAcquireContextW':self.put(v[0],55);ret=0 if self.case=='tls_rng_fail' else 1
        elif name=='CryptGenRandom':u.mem_write(v[2],bytes((i%255+1 for i in range(v[1]))));ret=1
        elif name=='CryptReleaseContext':ret=1
        elif name=='SetLastError':ret=0
        elif name=='GetLastError':ret=0 if self.case in ('reply_ack_zero','detach_at_reply','pipe_close_in','pipe_close_out') else 123
        elif name=='Sleep':
            self.tick+=v[0];state=self.get(self.mail+12)
            if self.case=='detach_pending' and self.query_sent and self.pending=='idle' and self.tick>=getattr(self,'reply_tick',self.tick)+1000:self.put(self.stopaddr,1)
            if state==2 and not self.launched:self.launched=True;self.put(self.mail+24,7 if self.case in ('resync','resync_noise','qt_first','qt_silent_cycle') else 4)
            if self.case in ('resync','resync_noise','qt_first','qt_silent_cycle') and self.phone.feeds_sent>=3 and not self.phone.queue and not getattr(self,'stop_sent',0):self.stop_sent=1;self.put(self.mail+24,8)
            if state==10 and self.case=='no_reenumerate':pass
            elif state==10 and v[0]==50 and self.notify:
                self.captured=self.summary();self.put(self.stopaddr,1)
            if state in (7,12) and v[0]==50:self.captured=self.summary();self.put(self.stopaddr,1)
            if self.tick>200000:self.put(self.stopaddr,1)
        elif name=='WaitForSingleObject':ret=0
        elif name=='CreateMutexW':ret=10
        elif name=='CreateFileMappingW':
            global MIRROR_SIZE
            nm=bytes(u.mem_read(v[5],96)).decode('utf-16le','ignore').split(chr(0))[0] if v[5] else ''   # G Market's video/audio rings are not mapped here
            ret=0 if ('Video' in nm or 'Audio' in nm) else 17 if v[4]==32 else 14 if v[4]==40 else 15 if v[4]==6160 else 16 if v[4]>0x300000 else 11   # 32: AzeraIPhone.Time
            if ret==16:MIRROR_SIZE=v[4];assert v[4]<=0x400000
        elif name=='MapViewOfFile':ret={14:0x740000,15:0x750000,16:self.mirror,17:0x8f0000}.get(v[0],self.mail)
        elif name=='GetModuleFileNameW':u.mem_write(v[1],'AzeraIPhone.dll\0'.encode('utf-16le'));ret=15
        elif name=='CreateFileW':
            path=bytearray();p=v[0]
            while True:
                c=bytes(u.mem_read(p,2));p+=2
                if c==b'\0\0':break
                path.extend(c)
            self.hostpath=path.decode('utf-16le');self.write_path=self.hostpath;ret=42 if v[1]==0x40000000 else 40 if self.hostfile is not None and self.hostpath.endswith(('.host','.pair')) else 0xffffffff
        elif name=='WriteFile':self.files[self.write_path]=bytes(u.mem_read(v[1],v[2]));self.put(v[3],v[2]);ret=0 if self.case=='archive_fail' else 1
        elif name=='FlushFileBuffers':ret=1
        elif name=='ReadFile':
            b=(self.hostfile or b'')[:v[2]];u.mem_write(v[1],b);self.put(v[3],len(b))
        elif name=='LoadLibraryW':ret=0x10000
        elif name=='InterlockedCompareExchange':
            ret=self.get(v[0])
            if ret==v[2]:self.put(v[0],v[1])
        elif name=='InterlockedExchange':
            ret=self.get(v[0]);self.put(v[0],v[1])
            if v[1]==0 and not self.worker:self.stopaddr=v[0]
        elif name=='CreateThread':self.worker=v[2];ret=12
        elif name=='register':self.notify=v[1]
        elif name=='info':ret=self.info
        elif name=='find':
            d=self.iface(v[1])
            if d is None or (self.case=='bad_cache' and d[6]==0x2a):ret=0
            else:self.u.mem_write(self.native,struct.pack('<I',28)+d+b'\0'*15);ret=self.native
        elif name=='descriptor':
            self.last='descriptor';d=self.device if v[4]==1 else self.configs[v[5]];d=d[:v[7]];u.mem_write(v[8],d);self.transferred=len(d);ret=20
        elif name=='vendor':
            self.last='vendor';req=bytes(u.mem_read(v[4],8));self.vendor.append(req.hex())
            if req[:2]==b'\x02\x01' and req[4]&0x80:self.hcd2_toggle_bad=False;self.clear_halts=getattr(self,'clear_halts',0)+1   # CLEAR_FEATURE(HALT) on an IN endpoint: both toggles DATA0
            if req[:2]==b'\x80\x08':u.mem_write(v[5],bytes([self.active]));self.transferred=1
            elif req[0]==0xc0:
                # usbmuxd mode protocol: GET_MODE 0x45 (4 bytes), SET_MODE 0x52 index=mode (1 byte, 0 = accepted)
                assert v[3]&0x80 and req[1] in (0x45,0x52),req.hex()
                if req[1]==0x45:assert struct.unpack_from('<HHH',req,2)==(0,0,4);reply=bytes([3,3,3,0]) if self.phase==4 else bytes([5,3,3,0])
                else:assert struct.unpack_from('<HHH',req,2) in ((0,2,1),(0,0,1)),req.hex();reply=b'\x01' if self.case=='mode_refused' else b'\x00'
                u.mem_write(v[5],reply);self.transferred=len(reply)
            else:
                assert (req[0] in (0x40,0x02) or req[:2]==bytes([0,9])) and v[3]&0x80==0 and struct.unpack_from('<H',req,6)[0]==0,req.hex();self.transferred=0
            ret=20
        elif name=='openpipe':
            desc=bytes(u.mem_read(v[1],7));assert desc[1]==5 and desc[3]==2 and desc[2] in (0x86,0x85,5,4),desc.hex()
            ret=0 if (self.case=='open_in_fail' and desc[2]&128) or (self.case=='open_out_fail' and not desc[2]&128) else 31 if desc[2]&128 else 30
            if self.phase!=4 and desc[2] in (0x85,4):ret=41 if desc[2]&128 else 40   # 2.0.4: usbmux inside capture config 5 has its own pipes
        elif name=='bulk':
            self.last='bulk';self.aborted=False;self.short_data=None
            muxpipe=self.phase==4 or v[0] in (40,41)
            if v[0] in (30,40):
                b=bytes(u.mem_read(v[5],v[4]));self.transferred=len(b)
                failure=(self.case=='hello_write_fail' and len(b)==20) or (self.case=='setup_write_fail' and len(b)==17) or (self.case=='syn_write_fail' and len(b)>=36 and b[29]==2) or (self.case=='ack_write_fail' and len(b)>=36 and b[29]==16)
                if self.query_sent and len(b)==36 and b[29]==16 and self.case in ('reply_ack_zero','reply_ack_error'):failure=True
                if failure:
                    self.pending=None;u.reg_write(UC_ARM_REG_R0,0);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR));return
                if getattr(self,'car_hcd',False) and muxpipe and len(b)>512:
                    # the car's HCD (2.0.10 car run): a multi-packet bulk OUT never completes
                    self.big_writes=getattr(self,'big_writes',0)+1;self.transferred=0;self.pending='idle';ret=20
                    u.reg_write(UC_ARM_REG_R0,ret);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR));return
                if muxpipe and b:
                    # one-packet pieces of a usbmux packet (2.0.11 driver): reassemble by its length, as the phone does
                    self.out_parts=getattr(self,'out_parts',b'')+b
                    if len(self.out_parts)>=8 and len(self.out_parts)>=int.from_bytes(self.out_parts[4:8],'big'):
                        b,self.out_parts=self.out_parts,b''
                    else:b=b''
                if b:
                    if muxpipe:self.mux_out(b)
                    else:self.phone.host(b)
                self.pending=None
            else:
                assert v[3]&0x200,('short input flag missing',v,self.case,self.get(self.mail+8),self.calls[-25:])
                self.pending_buffer=v[5];self.read_requests.append(v[4])
                if getattr(self,'car_hcd2',False):
                    self.hcd2_read(v,muxpipe);u.reg_write(UC_ARM_REG_R0,20);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR));return
                if muxpipe:
                    if self.query_sent:self.reply_tick=getattr(self,'reply_tick',self.tick)
                    if not self.readbuf and self.mux_rx:self.readbuf=self.mux_rx.pop(0)
                elif not self.readbuf and self.phone.queue:self.readbuf=self.phone.queue.pop(0)
                if self.case=='syn_exact' and self.phase==4 and self.readbuf and self.readbuf[0:4]==struct.pack('>I',6) and self.readbuf[29]==18:assert v[4]==36,('oversized SYN read',v[4])
                if self.readbuf and self.case=='exact_reply_frames' and not self.query_sent:assert v[4]==len(self.readbuf),(v[4],len(self.readbuf))
                if getattr(self,'car_hcd',False) and muxpipe and self.readbuf and (v[4]>len(self.readbuf) or len(self.readbuf)>512):
                    # The car's HCD (2.0.4 car run): a read that ends in a short packet never
                    # completes; after cancel, a multi-packet read keeps only its last packet,
                    # written at the buffer start. 2.0.16 car run: this also holds when the
                    # read asks for exactly 512 bytes (a 950-byte reply arrived as its last 438).
                    n=len(self.readbuf);tail=n%512 or 512
                    self.short_data=self.readbuf[n-tail:] if n>512 else self.readbuf;self.readbuf=b'';self.transferred=0;self.pending='idle'
                elif self.readbuf:
                    if self.query_sent and self.case=='detach_at_reply':self.put(self.stopaddr,1)
                    n=min(v[4],len(self.readbuf));
                    if self.case=='coalesced' and not muxpipe:
                        while self.phone.queue and n==len(self.readbuf) and len(self.readbuf)+len(self.phone.queue[0])<=v[4]:self.readbuf+=self.phone.queue.pop(0);n=len(self.readbuf)
                    u.mem_write(v[5],self.readbuf[:n]);self.readbuf=self.readbuf[n:];self.transferred=n;self.pending=None
                else:self.transferred=0;self.pending='idle'
            ret=20
        elif name=='complete':ret=0 if self.last=='bulk' and self.pending=='idle' and (not self.aborted or (self.case in ('syn_stuck','reply_stuck','partial_reply_stuck') and not self.late_complete) or (self.case=='late_reply_reap' and self.tick<self.reply_tick+1300)) else 1
        elif name=='abort':
            self.aborted=True
            if getattr(self,'car_hcd2',False):
                # musbhcd.dll c08c96a0: FlushFIFO (a packet stuck because it did not fit is lost) and ClrDataTog
                if getattr(self,'hcd2_hang',False):self.hcd2_cur=self.hcd2_cur[512:];self.hcd2_hang=False;self.hcd2_lost=getattr(self,'hcd2_lost',0)+1
                self.hcd2_toggle_bad=True
        elif name=='status':
            if self.case=='partial_reply_stuck' and self.query_sent and self.pending=='idle':u.mem_write(self.pending_buffer,struct.pack('>I',297));self.transferred=4
            if getattr(self,'short_data',None):u.mem_write(self.pending_buffer,self.short_data);self.transferred=len(self.short_data);self.short_reads=getattr(self,'short_reads',0)+(1 if self.aborted else 0)
            self.put(v[1],self.transferred);self.put(v[2],0)
        elif name=='close':ret=1
        elif name=='closepipe':ret=0 if (self.case=='pipe_close_in' and v[0]==31) or (self.case=='pipe_close_out' and v[0]==30) else 1
        elif name not in ('ReleaseMutex','CloseHandle','closepipe','unregister','UnmapViewOfFile'):raise AssertionError(name)
        u.reg_write(UC_ARM_REG_R0,ret);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
    def hcd2_read(self,v,muxpipe):
        """2.0.18 model of the car's musbhcd.dll bulk IN, from its decompile:
        - a transfer completes only when exactly the requested bytes have arrived;
          a short packet does not end it (the host asks for more into the same buffer);
        - a packet bigger than the space left hangs the transfer until abort, and
          the abort's FIFO flush loses it;
        - abort clears the host's data toggle, so (worst case) the phone's next
          packet is dropped as a duplicate unless CLEAR_FEATURE(HALT) follows.
        Each queued phone item is one USB transfer, sent as 512-byte packets."""
        u=self.u;src=self.mux_rx if muxpipe else self.phone.queue;R=v[4];buf=b''
        if not hasattr(self,'hcd2_cur'):self.hcd2_cur=b'';self.hcd2_toggle_bad=False
        self.hcd2_hang=False
        self.hcd2_mux_data=False
        while len(buf)<R:
            if not self.hcd2_cur:
                if not src:break
                if muxpipe and getattr(self,'hcd2_mux_data',False):break   # TCP window: the phone's next data segment waits for our ACK
                self.hcd2_cur=src.pop(0);self.hcd2_mux_data=muxpipe and len(self.hcd2_cur)>36;continue
            pk=self.hcd2_cur[:512]
            if self.hcd2_toggle_bad:self.hcd2_toggle_bad=False;self.hcd2_cur=self.hcd2_cur[len(pk):];self.hcd2_dropped=getattr(self,'hcd2_dropped',0)+1;continue
            if len(pk)>R-len(buf):self.hcd2_hang=True;self.hcd2_hangs=getattr(self,'hcd2_hangs',0)+1;self.hcd2_hang_log=getattr(self,'hcd2_hang_log',[])+[(muxpipe,R,len(buf),len(pk),bytes(pk[4:8]),bytes(pk[16:20]),self.tick)];break
            buf+=pk;self.hcd2_cur=self.hcd2_cur[len(pk):]
        if buf:u.mem_write(v[5],buf)
        self.transferred=len(buf);self.pending=None if R and len(buf)==R else 'idle'
        if self.pending is None:self.hcd2_completed=getattr(self,'hcd2_completed',0)+1
    def mux_out(self,b):
        self.mux_writes.append(b)
        if len(b)==20 and b[:8]==struct.pack('>II',0,20):
            if self.case=='hello_read_fail':return
            self.mux_rx.append(struct.pack('>IIIII',0,20,99 if self.case=='bad_version' else 2,0,0));return
        if len(b)>=8 and struct.unpack_from('>I',b)[0]==2:return
        if len(b)<36 or struct.unpack_from('>I',b)[0]!=6:return
        flags=b[16+13];payload=b[16+20:]
        if flags==2:
            self.xml_off=0   # new TCP connection: server data restarts after the SYN
            if self.case!='syn_stuck':
                if self.case.startswith('car_replay_'):
                    run=int(self.case.rsplit('_',1)[1]);raw=(ROOT/f'iphone-usb/evidence/car-syn-reply-validation-20261012/AzeraIPhone-run-{run:08X}-transfers.bin').read_bytes()
                    count=struct.unpack_from('<I',raw,8)[0]
                    reply=next(raw[16+i*96+32:16+i*96+68] for i in range(count) if struct.unpack_from('<I',raw,16+i*96)[0]==4 and struct.unpack_from('<I',raw,16+i*96+16)[0]==36)
                    self.mux_rx.append(reply)
                else:self.mux_rx.append(mux_tcp(100,99 if self.case=='bad_syn' else 1,4 if self.case=='syn_refused' else 18,b'',17))
        elif payload:
            if self.case.startswith('tls_') and not payload[4:8]==b'<?xm':
                self.tls_bytes+=payload
                if len(self.tls_bytes)<5+int.from_bytes(self.tls_bytes[3:5],'big'):return
                ack=int.from_bytes(b[20:24],'big')+len(payload)
                if self.case=='tls_silent':return
                if self.case=='tls_reset':self.mux_rx.append(mux_tcp(self.server_seq,ack,4,b'',21));return
                if self.case=='tls_ack_storm':self.mux_rx.extend([mux_tcp(self.server_seq,ack,16,b'',21)]*65);return
                if self.case=='tls_bad_version':record=b'\x16\x03\x04\x00\x02AB'
                elif self.case=='tls_oversized':record=b'\x16\x03\x03\xff\xff'
                elif self.case in ('tls_unsupported_cipher','tls_bad_key_exchange'):
                    hello=b'\x03\x03'+b'R'*32+b'\x00'+(b'\xc0\x2f' if self.case=='tls_bad_key_exchange' else b'\x00\x35')+b'\x00'
                    hs=b'\x02'+len(hello).to_bytes(3,'big')+hello
                    if self.case=='tls_bad_key_exchange':hs+=b'\x0c\x00\x00\x01\x03'
                    record=b'\x16\x03\x03'+len(hs).to_bytes(2,'big')+hs
                else:record=b'\x15\x03\x03\x00\x02\x02\x28'
                pure=mux_tcp(self.server_seq,ack,16,b'',21)
                if self.case=='tls_coalesced_alert':self.mux_rx.append(pure+mux_tcp(self.server_seq,ack,16,record,22));return
                self.mux_rx.append(pure)
                if self.case=='tls_split_alert':
                    self.mux_rx.extend([mux_tcp(self.server_seq,ack,16,record[:5],22),mux_tcp(self.server_seq+5,ack,16,record[5:],23)]);return
                self.mux_rx.append(mux_tcp(self.server_seq,ack,16,record,22));return
            self.query_sent=True
            if self.case in ('reply_timeout','reply_stuck','late_reply_reap','partial_reply_stuck','detach_pending'):return
            ack=int.from_bytes(b[20:24],'big')+len(payload);off=getattr(self,'xml_off',0)
            if self.case=='exact_reply_frames' and not off:
                xml=QUERY_XML+b' '*(297-len(QUERY_XML));body=struct.pack('>I',len(xml));self.xml_off=4+len(xml)
                self.mux_rx.extend([mux_tcp(101,ack,16,body,18),mux_tcp(105,ack,16,xml,19)]);return
            # 2.0.1: the driver asks for DevicePublicKey before pairing; this phone fixture cannot pair.
            if b'<string>DevicePublicKey</string>' in payload:
                xml=b'<?xml version="1.0"?><plist version="1.0"><dict><key>Error</key><string>MissingValue</string><key>Request</key><string>GetValue</string></dict></plist>'
            else:xml=START_XML if b'<string>StartSession</string>' in payload else QUERY_XML
            app=struct.pack('>I',len(xml))+xml
            reply=mux_tcp((1 if self.case.startswith('car_replay_') else 101)+off,ack,16,app,18);self.xml_off=off+len(app)
            if self.case.startswith('car_replay_'):reply=reply[:8]+struct.pack('>I',0xfaceface)+reply[12:]
            if self.case.startswith('tls_'):
                reply=mux_tcp(self.server_seq,int.from_bytes(b[20:24],'big')+len(payload),16,app,18)
                self.server_seq+=len(app)
            self.mux_rx.append(reply)
    def attach(self):
        a=next(x.address+0x10000 for x in self.p.DIRECTORY_ENTRY_EXPORT.symbols if x.name==b'USBDeviceAttach')
        self.u.mem_write(self.settings,struct.pack('<10I',40,0x05ac,0x12a8,*([0xffffffff]*7)))
        return self.call(a,[99,self.table,0,0,self.accept,self.settings,0])
    def run_worker(self):
        self.launched=False;self.captured=None;self.call(self.worker,[0])
    def summary(self):
        names='magic size generation state error steps config_count active_config qt_config qt_interface ep_in ep_out enable_count session display_w display_h clear_halt width height codec profile level pings syncs asyns feeds eats rels unknown feed_bytes max_feed start_tick first_feed_tick last_feed_tick end_tick rx_bytes tx_frames capture_used capture_records capture_truncated last_usb_error'.split()
        m=dict(zip(names,struct.unpack_from('<%dI'%len(names),self.u.mem_read(self.mirror,4*len(names)))))
        m['status_state']=self.get(self.mail+12);m['status_error']=hex(self.get(self.mail+16));return m
sys.path.insert(0,str(ROOT/'iphone-usb/tools'))
from read_mirror import decode as decode_mirror
results=[]
def check(case,cond,info):
    assert cond,(case,info);results.append({'case':case,'passed':True,'result':info})
# 1. Normal enumeration: driver sends the enable request and waits for the reconnect.
v=VM(4);assert v.attach()==1;v.run_worker();s=v.captured
check('normal phone: usbmuxd GET_MODE then SET_MODE 2 (IN form), waits for re-enumeration',s['status_state']==10 and v.vendor[-2:]==['c045000000000400','c052000002000100'] and '4052000002000000' not in v.vendor and s['enable_count']==1 and s['qt_config']==0,s)
# 2. Phone returns with five configurations and the capture config selected (registry value 5).
v.call(v.notify,[0,1,0,0,0,0]);v.enumerate(5)
assert v.attach()==1;v.run_worker();s=v.captured
w=v.phone.writes;kinds=[(struct.unpack_from('<I',b,4)[0],struct.unpack_from('<I',b,16)[0] if len(b)>=20 else 0) for b in w if len(b)>=8]
raw=bytes(v.u.mem_read(v.mirror,960));log=decode_mirror(raw)['attempt_log'];log=[r for r in log if r['event']!='usbmux_connect']
assert [r['event'] for r in log]==['attach','get_mode','borrowed_trust','set_mode_valeria','phone_detached','attach','get_mode','borrowed_trust','session_start','session_end'],log
assert log[0]['mux_configs']==[3,4] and log[0]['active']==3 and log[1]['mode_bytes']==[3,3,3,0] and log[2]['event']=='borrowed_trust' and log[3]['completed'] and log[3]['reply']==0 and log[3]['returned']==1,log
assert log[5]['capture_config']==5 and log[5]['capture_active']==1 and log[6]['mode_bytes']==[5,3,3,0] and log[9]['frames']==3 and log[7]['trust']!='no usbmux',log
check('capture config: full handshake, frames, clean close',s['status_state']==12 and s['state']==12 and s['error']==0 and s['feeds']==3 and s['width']==1126 and s['height']==2436
      and s['codec']==0x61766331 and s['profile']==0x64 and s['rels']==2 and s['qt_config']==5 and s['qt_interface']==2 and s['ep_in']==0x86 and s['ep_out']==5
      and s['display_w']==1920 and s['session']==1 and s['clear_halt']==3 and s['enable_count']==1,s)
order=[k for k in kinds]
assert order[0]==(0x70696e67,0) and kinds[1]==(0x6173796e,0x68706431) and kinds[2]==(0x6173796e,0x68706431) and kinds[3][0]==0x72706c79 and kinds[4]==(0x6173796e,0x68706131)
assert (0x6173796e,0x68706130) in kinds and kinds[-1][0]==0x72706c79 or (0x6173796e,0x68706430) in kinds
assert sum(1 for k in kinds if k==(0x6173796e,0x6e656564))==4,kinds   # one after CVRP plus one per FEED
assert '0201000086000000' in v.vendor and '0201000005000000' in v.vendor
from read_mirror import HEADER
raw=bytes(v.u.mem_read(v.mirror,HEADER+s['capture_used']));(ROOT/'iphone-usb/dist/mirror-sim-capture.bin').write_bytes(raw)
d=decode_mirror(raw)
check('offline decoder: H.264 stream rebuilt from captured frames',d['video']['frames']==3 and d['video']['width']==1126 and d['video']['sps_pps'] and d['video']['annexb_bytes']>100000,d['video'])
# Second session on the same boot requests the panel display size.
v.call(v.notify,[0,1,0,0,0,0]);v.phone=Phone('good');assert v.attach()==1;v.run_worker();s=v.captured
check('second session alternates DisplaySize to 800x480',s['state']==12 and s['session']==2 and s['display_w']==800 and s['display_h']==480,s)
hpd=[b for b in v.phone.writes if len(b)==219][0];assert struct.unpack_from('<d',hpd,0xac)[0]==800 and struct.unpack_from('<d',hpd,0xd3)[0]==480
# 2.0.19: continuous capture reads the capture interface first
v=VM(4,'qt_first');assert v.attach()==1;v.run_worker();v.call(v.notify,[0,1,0,0,0,0]);v.enumerate(5);v.phone=Phone('good');assert v.attach()==1;v.run_worker();s=v.captured or v.summary()
log=[r for r in decode_mirror(bytes(v.u.mem_read(v.mirror,960)))['attempt_log'] if r['event']!='usbmux_connect' and r['generation']==2]
ev=[r['event'] for r in log]
check('2.0.19 capture first: the session starts right after attach (before any pairing/TLS) and streams',s['status_state']==12 and s['feeds']==3 and ev.index('session_start')<(ev.index('borrowed_trust') if 'borrowed_trust' in ev else 99),ev)
v=VM(4,'qt_silent_cycle');assert v.attach()==1;v.run_worker();v.call(v.notify,[0,1,0,0,0,0]);v.enumerate(5);v.phone=Phone('qt_silent_cycle');assert v.attach()==1;v.run_worker();s=v.summary()
log=[r for r in decode_mirror(bytes(v.u.mem_read(v.mirror,960)))['attempt_log'] if r['event']!='usbmux_connect' and r['generation']==2]
ev=[r['event'] for r in log]
check('2.0.19 silent phone: capture first gives up after 4 s, pairs over usbmux, then restarts capture mode (SET_MODE 0) without a fault',
      ev[:4]==['attach','get_mode','session_start','qt_silent'] and 'borrowed_trust' in ev and ev[-1]=='qt_silent' and log[-1].get('step')=='paired, capture mode restarted' and v.vendor[-1]=='c052000000000100' and s['status_state']!=7,(ev,v.vendor[-3:],s['status_state'],s['status_error']))
for case in ('hcd2',):
    v=VM(4,'resync');v.car_hcd2=True;assert v.attach()==1;v.run_worker();v.call(v.notify,[0,1,0,0,0,0]);v.enumerate(5);v.phone=Phone('good');v.car_hcd2=True;assert v.attach()==1;v.run_worker();s=v.captured or v.summary()
    info=dict(state=s['status_state'],error=s['status_error'],feeds=s['feeds'],rx=s['rx_bytes'],requests=sorted(set(v.read_requests))[-6:],dropped=getattr(v,'hcd2_dropped',0),lost=getattr(v,'hcd2_lost',0),hangs=getattr(v,'hcd2_hangs',0),clear_halts=getattr(v,'clear_halts',0))
    nr=[r for r in decode_mirror(bytes(v.u.mem_read(v.mirror,960)))['attempt_log'] if r['event']=='qt_resync'];info['events']=nr
    check('2.0.18 car host model (exact-size completion, abort toggle reset): no packet dropped by the toggle, reads stay at most 16 KB',info['dropped']==0 and max(v.read_requests)<=16384,info)
    check('2.0.18 car host model: a FEED lost behind a short message is asked for again (NEED retry), and the capture keeps streaming to a clean close',s['status_state']==12 and s['feeds']>=2 and (info['lost']==0 or any(r['resyncs']&0x10000 for r in nr)),info)
    check('2.0.18 frames over one packet are read as whole packets then the exact tail',any(r>512 and r%512==0 for r in v.read_requests) and any(0<r<512 for r in v.read_requests),info['requests'])
for case in ('resync','resync_noise'):
    v=VM(4,case);assert v.attach()==1;v.run_worker();v.call(v.notify,[0,1,0,0,0,0]);v.enumerate(5);v.phone=Phone(case);assert v.attach()==1;v.run_worker();s=v.captured or v.summary()
    log=decode_mirror(bytes(v.u.mem_read(v.mirror,960)))['attempt_log'];rs=[r for r in log if r['event']=='qt_resync']
    check('2.0.18 continuous capture skips lost-packet debris and keeps streaming ('+case+')',s['status_state']==12 and s['feeds']==3 and len(rs)>=1,dict(state=s['status_state'],error=s['status_error'],feeds=s['feeds'],resyncs=rs))
for case,expect in [('coalesced',(12,0)),('inactive',(7,0x2120)),('bad_cache',(7,0x2124)),('silent',(7,0x212a))]:
    v=VM(5,case);assert v.attach()==1;v.run_worker();s=v.captured or v.summary()
    check('capture config '+case,(s['status_state'],s['error'] if s['state'] else int(s['status_error'],16))==expect,s)
v=VM(4,'no_reenumerate');assert v.attach()==1;v.run_worker();s=v.captured or v.summary()
log=decode_mirror(bytes(v.u.mem_read(v.mirror,960)))['attempt_log'];log=[r for r in log if r['event']!='usbmux_connect'];assert [r['event'] for r in log]==['attach','get_mode','borrowed_trust','set_mode_valeria','no_detach_10s'],log
check('enable sent but phone never re-enumerates',s['status_state']==7 and int(s['status_error'],16)==0x2121,s)
v=VM(4);assert v.attach()==1;v.run_worker();v.call(v.notify,[0,1,0,0,0,0]);v.phone=Phone('good');assert v.attach()==1;v.run_worker();s=v.captured
check('second attempt SET_MODE without SET_CONFIGURATION',s['enable_count']==2 and '0009030000000000' not in v.vendor and v.vendor[-2:]==['c045000000000400','c052000002000100'],s)
v=VM(4,'mode_refused');assert v.attach()==1;v.run_worker();log=decode_mirror(bytes(v.u.mem_read(v.mirror,960)))['attempt_log'];log=[r for r in log if r['event']!='usbmux_connect']
check('phone refusal byte is logged',log[3]['event']=='set_mode_valeria' and log[3]['reply']==1,log)
# Exact SYN response isolates the car's oversized-read stall.
v=VM(4,'syn_exact');assert v.attach()==1;v.run_worker()
check('SYN response uses exact 36-byte read; connected traffic uses one-packet drain reads',v.read_requests[:2]==[20,36] and all(n==512 for n in v.read_requests[2:]),v.read_requests)
# Replay no SYN response and cancellation that remains pending after deadline.
v=VM(4,'syn_stuck');assert v.attach()==1;v.run_worker()
log=decode_mirror(bytes(v.u.mem_read(v.mirror,960)))['attempt_log']
check('stuck connect never submits SET_MODE',v.vendor==['8008000000000100','c045000000000400'] and log[-1]['event']=='enable_not_submitted' and not log[-1]['submitted'] and v.summary()['error']==0x212b,log)
assert 'closepipe' not in v.calls
assert v.attach()==0
v.call(v.notify,[0,1,0,0,0,0]);assert v.attach()==0
check('unresolved transfer remains retained after detach', 'closepipe' not in v.calls, v.summary())
v.late_complete=True;v.case='good';v.readbuf=b'';v.mux_rx=[]
assert v.attach()==1
check('detach plus late transfer completion allows safe reconnect', 'close' in v.calls and 'closepipe' in v.calls,v.summary())
v.run_worker();assert v.read_requests[-1]>=1
from read_transfers import decode as decode_transfers
for case,expected,usb in [('hello_write_fail','hello write','0x7b'),('hello_read_fail','hello read','0x2002'),('setup_write_fail','v2 setup write','0x7b'),('syn_write_fail','SYN write','0x7b'),('ack_write_fail','ACK write','0x7b'),('open_in_fail','open IN pipe','0x7b'),('open_out_fail','open OUT pipe','0x7b'),('bad_version','version validation','0x0'),('bad_syn','SYN reply validation','0x0'),('syn_refused','phone RST/refused','0x0'),('syn_stuck','SYN reply read','0x2001')]:
    t=VM(4,case);assert t.attach()==1;t.run_worker()
    archive=t.files['AzeraIPhone-run-00000001-mirror.bin']
    diag=decode_mirror(archive)['summary']['usbmux_connect']
    check('precise connect failure '+case,diag==dict(stage=expected,failed=True,usb_error=usb),diag)
    trace=decode_transfers(t.files['AzeraIPhone-run-00000001-transfers.bin'])
    assert trace['count']>=11
    if case=='open_out_fail':assert 'closepipe' in t.calls
# Driver archives survive re-enumeration with no UI running at all.
t=VM(4);assert t.attach()==1;t.run_worker()
first=t.files['AzeraIPhone-run-00000001-transfers.bin']
assert decode_transfers(first)['count']>11
for run in range(2,10):
    t.call(t.notify,[0,1,0,0,0,0]);assert t.attach()==1;t.run_worker()
    assert f'AzeraIPhone-run-{run:08X}-transfers.bin' in t.files
assert t.files['AzeraIPhone-run-00000001-transfers.bin']==first
check('every attachment archived through generation 9 without UI polling',True,sorted(t.files))
t=VM(4,'archive_fail');assert t.attach()==1;t.run_worker()
log=decode_mirror(bytes(t.u.mem_read(t.mirror,960)))['attempt_log']
check('archive write failure is reported',any(r['event']=='archive_failed' for r in log),log)
for run in range(1,5):
    t=VM(4,f'car_replay_{run}');assert t.attach()==1;t.run_worker()
    diag=decode_mirror(t.files['AzeraIPhone-run-00000001-mirror.bin'])['summary']['usbmux_connect']
    trace=decode_transfers(t.files['AzeraIPhone-run-00000001-transfers.bin'])
    writes=[bytes.fromhex(r['first_bytes_hex']) for r in trace['entries'] if r['kind']=='bulk_out']
    assert any(len(b)==36 and b[29]==16 and struct.unpack_from('>II',b,20)==(1,1) for b in writes),writes
    assert any(b'<string>QueryType</string>' in b for b in t.mux_writes)
    check(f'actual car SYN reply {run}: host ACK and QueryType',diag==dict(stage='connected',failed=False,usb_error='0x0'),diag)
for case,err in [('reply_ack_zero',0),('reply_ack_error',123)]:
    t=VM(4,case);assert t.attach()==1;t.run_worker()
    decoded=decode_mirror(t.files['AzeraIPhone-run-00000001-mirror.bin']);diag=decoded['summary']['usbmux_connect'];events=decoded['usb_investigation']
    assert diag==dict(stage='reply ACK write',failed=True,usb_error=hex(err)),diag
    failed=[r for r in events if r['event']=='bulk_submit_after' and r['phase']==16 and r['handle']==0]
    assert failed and failed[0]['last_error']==err and not failed[0]['stopping'] and failed[0]['out_pipe']==30,events
    assert any(r['event']=='transfer_close_result' for r in events) and len(decoded['mux_reads'])>0
    check('QueryType ACK submission '+case,True,failed)
for case in ['pipe_close_in','pipe_close_out']:
    t=VM(4,case);assert t.attach()==1;t.run_worker()
    events=decode_mirror(t.files['AzeraIPhone-run-00000001-mirror.bin'])['usb_investigation']
    assert any(r['event']=='pipe_close_result' and not r['result'] for r in events),events
    assert any(r['event']=='cleanup_skipped_abandoned' and not r['abandoned_transfer'] for r in events),events
    check('pipe cleanup identifies retained owner '+case,True,events[-3:])
t=VM(4,'detach_at_reply');assert t.attach()==1;t.run_worker()
decoded=decode_mirror(t.files['AzeraIPhone-run-00000001-mirror.bin'])
assert decoded['summary']['usbmux_connect']['stage']=='lockdown reply read' and decoded['summary']['usbmux_connect']['failed']
assert any(r['stopping'] for r in decoded['usb_investigation'])
check('detach state during reply distinguished from zero-error ACK API failure',True,decoded['summary']['usbmux_connect'])
t.call(t.notify,[0,1,0,0,0,0]);used=t.get(t.mirror+37*4)
events=decode_mirror(bytes(t.u.mem_read(t.mirror,960+used)))['usb_investigation']
assert any(r['event']=='detach_callback' and r['stopping']==1 for r in events)
check('actual detach callback records timestamp and ownership',True,events[-1])
t=VM(4);assert t.attach()==1;t.run_worker()
decoded=decode_mirror(t.files['AzeraIPhone-run-00000001-mirror.bin'])
assert any(any(bytes.fromhex(f.get('payload_hex','')).endswith(QUERY_XML) for f in r['complete_mux_frames']) for r in decoded['mux_reads'])
check('complete QueryType response bytes retained for offline analysis',True,len(decoded['mux_reads']))
t=VM(4,'exact_reply_frames');assert t.attach()==1;t.run_worker()
assert t.read_requests[:2]==[20,36] and all(n==512 for n in t.read_requests[2:]),t.read_requests
check('lockdown reply read with one-packet drain reads (phone sends header+body in one packet)',True,t.read_requests)
for case,cause in [('reply_timeout','timeout'),('reply_stuck','timeout')]:
 t=VM(4,case);assert t.attach()==1;t.run_worker();d=decode_mirror(t.files['AzeraIPhone-run-00000001-mirror.bin'])
 assert d['summary']['receive_exit_cause']==cause,d['summary']
 assert any(r['event']=='pending_status_probe' for r in d['usb_investigation'])
 assert any(r['event']=='receive_wait_exit' and r['cause']==cause for r in d['usb_investigation'])
 if case=='reply_stuck':assert any(r['event']=='reap_complete_check' and not r['result'] for r in d['usb_investigation']) and t.attach()==0
 check('receive wait reason and cancellation '+case,True,d['summary']['receive_exit_cause'])
t=VM(4,'late_reply_reap');assert t.attach()==1;t.run_worker();d=decode_mirror(t.files['AzeraIPhone-run-00000001-mirror.bin'])
assert any(r['event']=='reap_close_result' and r['result']==1 for r in d['usb_investigation'])
t.call(t.notify,[0,1,0,0,0,0]);assert t.attach()==1
check('late completion is safely reaped before reconnect',True,d['usb_investigation'][-3:])
manifest=t.files['AzeraIPhone-current-runs.bin'];magic,size,tick,device,gen=struct.unpack('<5I',manifest)
assert magic==0x31565249 and size==20 and d['summary']['visit_identity']==dict(tick=tick,device=device)
check('visit manifest matches archived mirror identity',True,dict(tick=tick,device=device,generation=gen))
t=VM(4,'partial_reply_stuck');assert t.attach()==1;t.run_worker();d=decode_mirror(t.files['AzeraIPhone-run-00000001-mirror.bin'])
assert any(r['event']=='pending_status_probe' and r['reported_bytes']==4 and r['status_ok'] for r in d['usb_investigation'])
assert any(not r['completed'] for r in d['mux_reads'])
assert not any(r['event']=='response_ack_before' for r in d['usb_investigation'])
check('pending bytes preserved as evidence without protocol acceptance',True,len(d['mux_reads']))
t=VM(4,'detach_pending');assert t.attach()==1;t.run_worker();d=decode_mirror(t.files['AzeraIPhone-run-00000001-mirror.bin'])
assert d['summary']['receive_exit_cause']=='detach',d['summary']
assert any(r['event']=='receive_wait_exit' and r['cause']=='detach' for r in d['usb_investigation'])
check('detach cancellation is distinct from timeout cancellation',True,d['summary']['receive_exit_cause'])
import tempfile,subprocess
with tempfile.TemporaryDirectory() as folder:
 folder=Path(folder)
 for name,raw in t.files.items():
  if name.endswith(('mirror.bin','current-runs.bin')):(folder/name).write_bytes(raw)
 (folder/'AzeraIPhone-run-00000002-mirror.bin').write_bytes((ROOT/'iphone-usb/evidence/car-syn-reply-validation-20261012/AzeraIPhone-run-00000002-mirror.bin').read_bytes())
 visit=json.loads(subprocess.check_output([sys.executable,str(ROOT/'iphone-usb/tools/read_visit.py'),str(folder)],text=True))
 assert [r['current_visit'] for r in visit['archives']]==[True,False],visit
 check('visit decoder flags earlier numbered captures as stale',True,visit['archives'])
# Exercise actual pair parsing and ClientHello on ARM; no credentials are printed.
for case,stage in [('tls_split_alert','server alert'),('tls_coalesced_alert','server alert'),('tls_bad_key_exchange','ServerKeyExchange'),('tls_alert','server alert'),('tls_bad_version','record header validation'),('tls_oversized','record header validation'),('tls_unsupported_cipher','ServerHello'),('tls_silent','record header read')]:
 t=VM(4,case);t.hostfile=(ROOT/'iphone-usb/dist/AzeraIPhone.pair').read_bytes();assert t.attach()==1;t.run_worker()
 d=decode_mirror(t.files['AzeraIPhone-run-00000001-mirror.bin']);diag=d['summary']['tls_handshake']
 assert diag and diag['stage']==stage and diag['failed'],(case,diag,d['attempt_log'])
 assert any(r['phase']==22 and r['event']=='bulk_submit_before' and r['result']==512 for r in d['usb_investigation']),d['usb_investigation'][-5:]
 assert all(n==512 for n in t.read_requests[2:]),t.read_requests   # 2.0.5: one packet per read
 if case=='tls_bad_key_exchange':assert diag['cipher']=='0xc02f',diag
 if case=='tls_unsupported_cipher':assert diag['cipher']=='0x35',diag
 if case=='tls_alert':assert any(r['event']=='tls_record' and r['alert_level']==2 and r['alert_description']==40 for r in d['usb_investigation'])
 check('TLS framing and stop diagnostic '+case,True,diag)
t=VM(4,'tls_alert');t.hostfile=(ROOT/'iphone-usb/dist/AzeraIPhone.pair').read_bytes();assert t.attach()==1;t.run_worker()
d=decode_mirror(t.files['AzeraIPhone-run-00000001-mirror.bin'])
hello=[b for b in t.mux_writes if len(b)>36 and b[36]==22]
assert len(hello)==1 and len(hello[0])==120 and len(hello[0][36:])==84,[(len(b),b[36:41].hex()) for b in hello]
assert any(r['record_type']==22 and r['bytes']==84 and r['stored_bytes']==84 for r in d['tls_writes'])
empty=[r for r in d['usb_investigation'] if r['event']=='ack_only_consumed']
assert empty and empty[0]['rx_tcp']==t.server_seq,empty
check('ClientHello is one 84-byte TLS record in one 120-byte mux write',True,[len(b) for b in hello])
check('empty mux ACK consumed without a response ACK or TLS bytes',True,empty)
t=VM(4,'tls_rng_fail');t.hostfile=(ROOT/'iphone-usb/dist/AzeraIPhone.pair').read_bytes();assert t.attach()==1;t.run_worker()
d=decode_mirror(t.files['AzeraIPhone-run-00000001-mirror.bin'])
assert d['summary']['tls_handshake']['stage']=='random provider' and d['summary']['tls_handshake']['failed'],d['summary']
assert not d['tls_writes'],d['tls_writes']
check('random provider failure is explicit and does not send ClientHello',True,d['summary']['tls_handshake'])
for case,event in [('tls_reset','mux_port_reset'),('tls_ack_storm','ack_only_consumed')]:
 t=VM(4,case);t.hostfile=(ROOT/'iphone-usb/dist/AzeraIPhone.pair').read_bytes();assert t.attach()==1;t.run_worker()
 d=decode_mirror(t.files['AzeraIPhone-run-00000001-mirror.bin'])
 matches=[r for r in d['usb_investigation'] if r['event']==event]
 assert matches,(case,d['usb_investigation'][-5:])
 assert d['summary']['tls_handshake']['failed'],d['summary']
 if case=='tls_ack_storm':assert len(matches)==65,len(matches)
 check('TLS bounded failure '+case,True,d['summary']['tls_handshake'])
report={'binary_sha256'  :hashlib.sha256(PATH.read_bytes()).hexdigest(),'mirror_mapping_bytes':MIRROR_SIZE,'hardware_tested':False,'cases':results}
(ROOT/'iphone-usb/dist/mirror-arm-test-results.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2)[:4000])


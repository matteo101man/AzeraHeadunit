"""2.0.1 car-side pairing: the actual ARM driver (dist/AzeraIPhone.dll) pairs with
a simulated iPhone, end to end, with every cryptographic check done independently
by Python's `cryptography` and OpenSSL. No hardware.

Run 1 (new car, new phone):
  QueryType -> GetValue DevicePublicKey -> the car makes its identity (two RSA-2048
  keys, root + host certificates) -> Pair (phone answers PairingDialogResponsePending
  twice, as while "Trust This Computer?" is showing, then accepts) -> the request's
  certificates are verified here -> AzeraIPhone.identity + AzeraIPhone.pair are saved ->
  StartSession -> TLS with an OpenSSL server that REQUIRES a client certificate chaining
  to the RootCertificate the car sent in Pair.
Run 2 (same car, same phone, re-plugged): no Pair request at all; StartSession + TLS
  straight from the saved files (the phone would not ask again).
"""
from pathlib import Path
import ssl,struct,json,hashlib,random,plistlib,base64,sys
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/"analysis/collector-tools"))
from unicorn.arm_const import UC_ARM_REG_CPSR
from cryptography import x509
from cryptography.hazmat.primitives import hashes,serialization
from cryptography.hazmat.primitives.asymmetric import rsa,padding
HERE=Path(__file__).resolve().parent
src=(HERE/'mirror_arm_test.py').read_text().split('results=[]')[0]
src=src.replace('        self.u.emu_start(address,0,count=60000000)',
 "        for chunk in range(400):\n            self.u.emu_start(address,0,count=100000000)\n            if self.u.reg_read(UC_ARM_REG_PC)==0x50fff0:break\n            address=self.u.reg_read(UC_ARM_REG_PC)|(1 if self.u.reg_read(UC_ARM_REG_CPSR)&32 else 0)\n            print('ARM pairing continuation',chunk+1,flush=True)")
# Files the driver writes are read back (identity, pair); a seeded RNG instead of the fixed pattern.
src=src.replace("40 if self.hostfile is not None and self.hostpath.endswith(('.host','.pair')) else 0xffffffff",
                "40 if self.hostpath in self.files or (self.hostfile is not None and self.hostpath.endswith(('.host','.pair'))) else 0xffffffff")
src=src.replace("b=(self.hostfile or b'')[:v[2]]","b=(self.files.get(self.hostpath) or self.hostfile or b'')[:v[2]]")
src=src.replace("u.mem_write(v[2],bytes((i%255+1 for i in range(v[1]))))","u.mem_write(v[2],self.rng.randbytes(v[1]))")
assert src.count('self.rng.randbytes')==1 and src.count('self.files.get(self.hostpath)')==1
scope={'__file__':str(HERE/'mirror_arm_test.py'),'UC_ARM_REG_CPSR':UC_ARM_REG_CPSR}
exec(src,scope)
VM=scope['VM'];tcp=scope['mux_tcp'];ROOT=scope['ROOT']
device_key=rsa.generate_private_key(public_exponent=65537,key_size=2048)
device_pem=device_key.public_key().public_bytes(serialization.Encoding.PEM,serialization.PublicFormat.PKCS1)
import datetime
def phone_cert(k):
    name=x509.Name([x509.NameAttribute(x509.oid.NameOID.COMMON_NAME,'Simulated iPhone')])
    now=datetime.datetime.now(datetime.timezone.utc)
    return x509.CertificateBuilder().subject_name(name).issuer_name(name).public_key(k.public_key()).serial_number(7).not_valid_before(now-datetime.timedelta(days=1)).not_valid_after(now+datetime.timedelta(days=30)).sign(k,hashes.SHA256())
checks=[]
def check(name,cond,info=None):
    assert cond,(name,info);checks.append({'check':name,'passed':True,**({'info':info} if info is not None else {})})
def verify_signed_by(cert,issuer_public):
    issuer_public.verify(cert.signature,cert.tbs_certificate_bytes,padding.PKCS1v15(),cert.signature_hash_algorithm)
class Phone(VM):
    def __init__(self,files,pending=2,deny=False,trusted=None,phase=4):
        self.rng=random.Random(20261120);self.input=self.output=None;self.peer=None;self.peer_done=False;self.peer_error=None
        self.seq=101;self.requests=[];self.pair_requests=[];self.pending_left=pending;self.deny=deny;self.trusted_root,self.host_id=trusted or (None,None)
        super().__init__(phase,'pair_peer');self.files=dict(files)
        self.car_hcd=phase==5   # 2.0.5: the car HCD's short-packet behaviour (mirror_arm_test bulk)
        self.car_hcd2=phase==5   # 2.0.18: exact-size completion and abort toggle reset (musbhcd.dll decompile)
    def seg(self,ack,payload,flags=16):
        b=tcp(self.seq,ack,flags,payload,22);self.seq+=len(payload);return b[:8]+struct.pack('>I',0xfaceface)+b[12:]
    def send(self,ack,payload):
        # 2.0.17: a real TCP peer never has more than the host's window in flight;
        # each segment is its own USB transfer, sent after the previous one is read.
        w=getattr(self,'host_window',None)
        if not w or len(payload)<=w:self.mux_rx.append(self.seg(ack,payload));return
        self.windowed=getattr(self,'windowed',0)+1
        for i in range(0,len(payload),w):self.mux_rx.append(self.seg(ack,payload[i:i+w]))
    def reply(self,ack,d):
        xml=plistlib.dumps(d);self.send(ack,struct.pack('>I',len(xml))+xml)
    def start_tls(self):
        ctx=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER);ctx.minimum_version=ctx.maximum_version=ssl.TLSVersion.TLSv1_2
        ctx.set_ciphers('ECDHE-RSA-AES128-GCM-SHA256');ctx.set_ecdh_curve('prime256v1')
        import tempfile,os
        d=tempfile.mkdtemp();cp=os.path.join(d,'c.pem');kp=os.path.join(d,'k.pem')
        open(cp,'wb').write(phone_cert(device_key).public_bytes(serialization.Encoding.PEM))
        open(kp,'wb').write(device_key.private_bytes(serialization.Encoding.PEM,serialization.PrivateFormat.TraditionalOpenSSL,serialization.NoEncryption()))
        ctx.load_cert_chain(cp,kp)
        ctx.verify_mode=ssl.CERT_REQUIRED;ctx.load_verify_locations(cadata=self.trusted_root.decode())   # the car must chain to the root it paired with
        self.input=ssl.MemoryBIO();self.output=ssl.MemoryBIO();self.peer=ctx.wrap_bio(self.input,self.output,server_side=True)
    def mux_out(self,b):
        self.mux_writes.append(b)
        if len(b)==20 and b[:8]==struct.pack('>II',0,20):self.mux_rx.append(struct.pack('>IIIII',0,20,2,0,0));return
        if len(b)<36 or b[3]!=6:return
        self.host_window=int.from_bytes(b[30:32],'big')<<8
        if b[29]==2:self.mux_rx.append(tcp(100,1,18,b'',17));return
        payload=b[36:]
        if not payload:return
        ack=int.from_bytes(b[20:24],'big')+len(payload)
        if self.peer is None:
            self.pending_app=getattr(self,'pending_app',b'')+payload   # a 5 KB Pair request spans TCP segments
            if len(self.pending_app)<4 or len(self.pending_app)<4+struct.unpack('>I',self.pending_app[:4])[0]:self.send(ack,b'');return
            payload,self.pending_app=self.pending_app,b''
            req=plistlib.loads(payload[4:]);self.requests.append(req['Request'] if req.get('Request')!='GetValue' else 'GetValue '+req.get('Key',''))
            kind=self.requests[-1]
            if kind=='QueryType':
                xml=plistlib.dumps({'Request':'QueryType','Type':'com.apple.mobile.lockdown'})
                if self.car_hcd:   # 2.0.5 car run: length prefix and plist as two segments (the last with PSH) in one USB read
                    self.split_query=True;self.mux_rx.append(self.seg(ack,struct.pack('>I',len(xml)))+self.seg(ack,xml,0x18));return
                self.send(ack,struct.pack('>I',len(xml))+xml);return
            if kind=='GetValue DevicePublicKey':self.reply(ack,{'Request':'GetValue','Key':'DevicePublicKey','Value':device_pem});return
            if kind=='Pair':
                self.pair_requests.append(req)
                if self.pending_left:self.pending_left-=1;self.reply(ack,{'Request':'Pair','Error':'PairingDialogResponsePending'});return
                if self.deny:self.reply(ack,{'Request':'Pair','Error':'UserDeniedPairing'});return
                rec=req['PairRecord'];self.validate(req);self.trusted_root=rec['RootCertificate'];self.host_id=rec['HostID']
                self.reply(ack,{'Request':'Pair','EscrowBag':bytes(self.rng.randbytes(1300))});return
            if kind=='StartSession':
                if self.trusted_root is None or req.get('HostID')!=self.host_id:self.reply(ack,{'Request':'StartSession','Error':'InvalidHostID'});return
                self.reply(ack,{'Request':'StartSession','SessionID':'PAIRTEST','EnableSessionSSL':True});self.start_tls();return
            self.reply(ack,{'Request':kind,'Error':'UnhandledRequest'});return
        self.input.write(payload)
        if self.peer_done:   # phone-clock GetValue inside the TLS session
            try:data=self.peer.read(8192)
            except (ssl.SSLWantReadError,ssl.SSLError):data=b''
            while len(data)>=4 and len(data)>=4+struct.unpack('>I',data[:4])[0]:
                n=struct.unpack('>I',data[:4])[0];r=plistlib.loads(data[4:4+n]);data=data[4+n:]
                v=1795142400.25 if r.get('Key')=='TimeIntervalSince1970' else -18000
                x=plistlib.dumps({'Request':'GetValue','Value':v});self.peer.write(struct.pack('>I',len(x))+x)
            out=self.output.read();self.send(ack,b'')
            if out:self.send(ack,out)
            return
        try:self.peer.do_handshake();self.peer_done=True
        except ssl.SSLWantReadError:pass
        except ssl.SSLError as error:self.peer_error=str(error)
        self.send(ack,b'')
        data=self.output.read()
        if data:self.send(ack,data)
    def validate(self,req):
        rec=req['PairRecord']
        check('Pair: ProtocolVersion 2, ExtendedPairingErrors',req.get('ProtocolVersion')=='2' and req['PairingOptions'].get('ExtendedPairingErrors') is True)
        check('Pair: record keys',sorted(rec)==['DeviceCertificate','HostCertificate','HostID','RootCertificate','SystemBUID'],sorted(rec))
        root=x509.load_pem_x509_certificate(rec['RootCertificate']);host=x509.load_pem_x509_certificate(rec['HostCertificate']);dev=x509.load_pem_x509_certificate(rec['DeviceCertificate'])
        verify_signed_by(root,root.public_key());verify_signed_by(host,root.public_key());verify_signed_by(dev,root.public_key())
        check('root self-signed; host and device certificates signed by the root (SHA-256)',root.signature_hash_algorithm.name=='sha256')
        check('names chain: host/device issuer = root subject, and neither looks self-issued',
              host.issuer==root.subject and dev.issuer==root.subject and host.subject!=host.issuer and dev.subject!=dev.issuer and root.subject==root.issuer,
              [root.subject.rfc4514_string(),host.subject.rfc4514_string(),dev.subject.rfc4514_string()])
        check('root is a CA, host/device are not',root.extensions.get_extension_for_class(x509.BasicConstraints).value.ca and not host.extensions.get_extension_for_class(x509.BasicConstraints).value.ca and not dev.extensions.get_extension_for_class(x509.BasicConstraints).value.ca)
        ku=host.extensions.get_extension_for_class(x509.KeyUsage).value
        check('host keyUsage digitalSignature+keyEncipherment (critical)',ku.digital_signature and ku.key_encipherment and host.extensions.get_extension_for_class(x509.KeyUsage).critical)
        check('subjectKeyIdentifier = SHA-1 of the public key',host.extensions.get_extension_for_class(x509.SubjectKeyIdentifier).value.digest==x509.SubjectKeyIdentifier.from_public_key(host.public_key()).digest)
        check('device certificate carries the phone\'s DevicePublicKey',dev.public_key().public_numbers()==device_key.public_key().public_numbers())
        check('RSA-2048, e=65537 for root and host',root.public_key().key_size==2048 and host.public_key().key_size==2048 and host.public_key().public_numbers().e==65537 and root.public_key().public_numbers().n!=host.public_key().public_numbers().n)
        check('validity 2025-2049, independent of the car clock',root.not_valid_before_utc.year==2025 and root.not_valid_after_utc.year==2049)
        check('HostID/SystemBUID are UUIDs',len(rec['HostID'])==36 and rec['HostID'].count('-')==4 and len(rec['SystemBUID'])==36)
def run(files,**kw):
    v=Phone(files,**kw);assert v.attach()==1;v.run_worker();return v
results={'binary_sha256':hashlib.sha256((ROOT/'iphone-usb/dist/AzeraIPhone.dll').read_bytes()).hexdigest(),'hardware_tested':False,'peer':ssl.OPENSSL_VERSION}
v=run({})
names=sorted(k for k in v.files if not k.startswith('AzeraIPhone-run') and 'current-runs' not in k)
check('run 1 lockdown order',v.requests[:6]==['QueryType','GetValue DevicePublicKey','Pair','Pair','Pair','StartSession'],v.requests)
check('run 1 retried Pair while the Trust prompt was pending',len(v.pair_requests)==3)
check('run 1 TLS with the car\'s new host certificate (client cert required)',v.peer_done and not v.peer_error,v.peer_error)
idf=[k for k in v.files if k.endswith('AzeraIPhone.identity')];pf=[k for k in v.files if k.endswith('AzeraIPhone.pair')]
check('identity and pair files saved',len(idf)==1 and len(pf)==1,names)
ident=v.files[idf[0]];pair=v.files[pf[0]]
check('identity file format AZID v1',ident[:4]==b'AZID' and struct.unpack_from('<I',ident,4)[0]==1,len(ident))
# The saved host key really is the private key of the host certificate (car-side keygen correctness).
at=88;blobs=[]
for i in range(4):n=struct.unpack_from('<I',ident,at)[0];blobs.append(ident[at+4:at+4+n]);at+=4+n
def parse_pkcs1(der):
    # minimal DER walk: SEQUENCE { INTEGER x9 }
    def tl(p,i):
        t=p[i];l=p[i+1];i+=2
        if l&0x80:k=l&0x7f;l=int.from_bytes(p[i:i+k],'big');i+=k
        return t,l,i
    t,l,i=tl(der,0);assert t==0x30;ints=[]
    while i<len(der):t,l,j=tl(der,i);assert t==2;ints.append(int.from_bytes(der[j:j+l],'big'));i=j+l
    return ints
for label,kder,cder in [('root',blobs[0],blobs[1]),('host',blobs[2],blobs[3])]:
    ver,n,e,d,p,q=parse_pkcs1(kder)[:6];cert=x509.load_der_x509_certificate(cder)
    check(f'{label} key: n = p*q, primes, e*d = 1 mod lcm, matches its certificate',
          n==p*q and e==65537 and (e*d)%((p-1)*(q-1))==1 and pow(pow(12345,e,n),d,n)==12345 and cert.public_key().public_numbers().n==n and p.bit_length()==1024 and q.bit_length()==1024)
check('pair file is the pair.h v1 layout (host cert, host key, device cert)',pair[:4]==b'AZP2' and struct.unpack_from('<I',pair,4)[0]==1)
saved={k:v.files[k] for k in idf+pf}
w=run(saved,trusted=(v.trusted_root,v.host_id))
check('run 2 (re-plug): no DevicePublicKey or Pair, straight StartSession',w.requests[:2]==['QueryType','StartSession'] and 'Pair' not in w.requests,w.requests)
check('run 2 TLS from the saved files',w.peer_done and not w.peer_error,w.peer_error)
x=run({idf[0]:ident},pending=1,deny=True)
check('Don\'t Trust: stops after UserDeniedPairing, nothing saved as a pair',not any(k.endswith('AzeraIPhone.pair') for k in x.files) and 'StartSession' not in x.requests,x.requests)
# 2.0.4, the car's real order: the phone first enumerates in configuration 1 (no
# usbmux), is switched to capture, and comes back in configuration 5, which carries
# usbmux beside the capture interface. Pairing must happen there, before video.
c=run({},phase=5)
check('capture config 5: Pair over its usbmux interface, then StartSession',c.requests[:6]==['QueryType','GetValue DevicePublicKey','Pair','Pair','Pair','StartSession'],c.requests)
check('capture config 5: TLS with the new pairing before video',c.peer_done and not c.peer_error,c.peer_error)
check('capture config 5: identity and pair files saved',any(k.endswith('AzeraIPhone.pair') for k in c.files))
check('car HCD: QueryType reply split in two segments (PSH on the last) and coalesced in one USB read',getattr(c,'split_query',False) and c.requests[:2]==['QueryType','GetValue DevicePublicKey'],c.requests[:3])
check('car HCD: the 5 KB Pair request and TLS records are written one packet at a time (no multi-packet OUT)',getattr(c,'big_writes',0)==0,getattr(c,'big_writes',0))
check('car HCD: the car advertises a 256-byte window, so every phone segment is one short packet (multi-packet replies would lose all but the last packet)',getattr(c,'host_window',0)==256 and getattr(c,'windowed',0)>0,(getattr(c,'host_window',0),getattr(c,'windowed',0)))
check('car HCD (2.0.18 model): every cancelled read is followed by CLEAR_FEATURE(HALT), so no phone packet is lost to the toggle reset',getattr(c,'hcd2_dropped',0)==0 and getattr(c,'clear_halts',0)>0,(getattr(c,'hcd2_dropped',0),getattr(c,'hcd2_lost',0),getattr(c,'clear_halts',0),len(getattr(c,'hcd2_hang_log',[]))))
s5=c.captured
check('capture config 5: video session runs after pairing (frames, clean close; under the 2.0.18 car host model a FEED sent right behind a short message can be lost, and this one-shot lab mode has no NEED retry)',s5['feeds']>=1 and s5['state']==12 and s5['error']==0 and s5['ep_in']==0x86,{k:s5[k] for k in ('feeds','state','error','rx_bytes')})
d=run({k:c.files[k] for k in c.files if k.endswith(('AzeraIPhone.identity','AzeraIPhone.pair'))},trusted=(c.trusted_root,c.host_id),phase=5)
check('capture config 5 re-plug: no Pair, StartSession + TLS, then video',d.requests[:2]==['QueryType','StartSession'] and 'Pair' not in d.requests and d.peer_done and not d.peer_error and d.captured['feeds']>=1,(d.requests,d.captured['feeds']))
results['checks']=checks;results['run1_requests']=v.requests;results['run2_requests']=w.requests
(ROOT/'iphone-usb/dist/pair-arm-results.json').write_text(json.dumps(results,indent=2));print(json.dumps({'passed':len(checks),'failed':0},indent=2))

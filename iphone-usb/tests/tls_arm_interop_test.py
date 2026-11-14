"""Actual ARM driver against an independent OpenSSL peer; no hardware."""
from pathlib import Path
import ssl,struct,tempfile,json,hashlib
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/"analysis/collector-tools"))
from unicorn.arm_const import UC_ARM_REG_CPSR
HERE=Path(__file__).resolve().parent
scope={'__file__':str(HERE/'mirror_arm_test.py'),'UC_ARM_REG_CPSR':UC_ARM_REG_CPSR}
exec((HERE/'mirror_arm_test.py').read_text().split('results=[]')[0].replace('        self.u.emu_start(address,0,count=60000000)', "        for chunk in range(160):\n            self.u.emu_start(address,0,count=100000000)\n            if self.u.reg_read(UC_ARM_REG_PC)==0x50fff0:break\n            address=self.u.reg_read(UC_ARM_REG_PC)|(1 if self.u.reg_read(UC_ARM_REG_CPSR)&32 else 0)\n            print('ARM crypto continuation',chunk+1,'stage',self.get(self.mirror+45*4)&0xffff,'pc',hex(address),flush=True)"),scope)
VM=scope['VM'];tcp=scope['mux_tcp'];ROOT=scope['ROOT']
cert_scope={'__file__':str(HERE/'tls_interop_test.py')}
exec((HERE/'tls_interop_test.py').read_text().split('results=[]')[0],cert_scope)
key=cert_scope['key'];certificate=cert_scope['certificate'];serialization=cert_scope['serialization']
class Peer(VM):
 def __init__(self,context,pair):
  self.input=ssl.MemoryBIO();self.output=ssl.MemoryBIO();self.peer=context.wrap_bio(self.input,self.output,server_side=True);self.peer_done=False;self.peer_error=None;self.seq=101
  super().__init__(4,'openssl_peer');self.hostfile=pair
 def send(self,ack,payload):
  b=tcp(self.seq,ack,16,payload,22);self.mux_rx.append(b[:8]+struct.pack('>I',0xfaceface)+b[12:]);self.seq+=len(payload)
 def mux_out(self,b):
  self.mux_writes.append(b)
  if len(b)==20 and b[:8]==struct.pack('>II',0,20):self.mux_rx.append(struct.pack('>IIIII',0,20,2,0,0));return
  if len(b)<36 or b[3]!=6:return
  if b[29]==2:self.mux_rx.append(tcp(100,1,18,b'',17));return
  payload=b[36:]
  if not payload:return
  ack=int.from_bytes(b[20:24],'big')+len(payload)
  if payload[4:8]==b'<?xm':
   xml=scope['START_XML'] if b'<string>StartSession</string>' in payload else scope['QUERY_XML'];self.send(ack,struct.pack('>I',len(xml))+xml);return
  self.input.write(payload)
  try:self.peer.do_handshake();self.peer_done=True
  except ssl.SSLWantReadError:pass
  except ssl.SSLError as error:self.peer_error=str(error)
  self.send(ack,b'')
  data=self.output.read()
  if data:self.send(ack,data)
with tempfile.TemporaryDirectory() as directory:
 folder=Path(directory);ca_key=key();ca=certificate(ca_key,'ARM ca');host_key=key();host=certificate(host_key,'ARM host',ca,ca_key);server_key=key();server=certificate(server_key,'ARM phone',ca,ca_key)
 for name,cert in [('ca',ca),('server',server)]:(folder/(name+'.pem')).write_bytes(cert.public_bytes(serialization.Encoding.PEM))
 (folder/'server.key').write_bytes(server_key.private_bytes(serialization.Encoding.PEM,serialization.PrivateFormat.TraditionalOpenSSL,serialization.NoEncryption()))
 blob=struct.pack('<II',0x32505a41,1)+b'00112233-4455-6677-8899-AABBCCDDEEFF'.ljust(40,b'\0')+b'FFEEDDCC-BBAA-9988-7766-554433221100'.ljust(40,b'\0')
 for part in [host.public_bytes(serialization.Encoding.DER),host_key.private_bytes(serialization.Encoding.DER,serialization.PrivateFormat.TraditionalOpenSSL,serialization.NoEncryption()),server.public_bytes(serialization.Encoding.DER)]:blob+=struct.pack('<I',len(part))+part
 context=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER);context.minimum_version=ssl.TLSVersion.TLSv1_2;context.maximum_version=ssl.TLSVersion.TLSv1_2;context.set_ciphers('ECDHE-RSA-AES128-GCM-SHA256');context.set_ecdh_curve('prime256v1');context.load_cert_chain(str(folder/'server.pem'),str(folder/'server.key'));context.load_verify_locations(str(folder/'ca.pem'));context.verify_mode=ssl.CERT_REQUIRED
 v=Peer(context,blob);assert v.attach()==1;v.run_worker()
 from read_mirror import decode
 d=decode(v.files['AzeraIPhone-run-00000001-mirror.bin']);result={'binary_sha256':hashlib.sha256((ROOT/'iphone-usb/dist/AzeraIPhone.dll').read_bytes()).hexdigest(),'hardware_tested':False,'peer':ssl.OPENSSL_VERSION,'server_ok':v.peer_done,'server_error':v.peer_error,'tls':d['summary']['tls_handshake'],'read_sizes':v.read_requests,'trust':next(r['trust'] for r in d['attempt_log'] if r.get('trust')=='TLS session open') if any(r.get('trust')=='TLS session open' for r in d['attempt_log']) else None}
 (ROOT/'iphone-usb/dist/tls-arm-interop-results.json').write_text(json.dumps(result,indent=2));print(json.dumps(result,indent=2));assert v.peer_done and result['trust']=='TLS session open',result

"""Independent local OpenSSL TLS 1.2 peer; ephemeral credentials, no phone."""
from pathlib import Path
import ssl,struct,subprocess,tempfile,datetime,json,hashlib
from cryptography import x509
from cryptography.x509.oid import NameOID
from cryptography.hazmat.primitives import hashes,serialization
from cryptography.hazmat.primitives.asymmetric import rsa
ROOT=Path(__file__).resolve().parents[1]
def key():return rsa.generate_private_key(public_exponent=65537,key_size=2048)
def certificate(k,name,ca=None,ca_key=None):
 subject=x509.Name([x509.NameAttribute(NameOID.COMMON_NAME,name)])
 return x509.CertificateBuilder().subject_name(subject).issuer_name(ca.subject if ca else subject).public_key(k.public_key()).serial_number(x509.random_serial_number()).not_valid_before(datetime.datetime.utcnow()-datetime.timedelta(days=1)).not_valid_after(datetime.datetime.utcnow()+datetime.timedelta(days=1)).add_extension(x509.BasicConstraints(ca=ca is None,path_length=None),True).sign(ca_key or k,hashes.SHA256())
def exact(stream,n):
 b=b''
 while len(b)<n:
  x=stream.read(n-len(b))
  if not x:raise RuntimeError('Client ended early')
  b+=x
 return b
results=[]
with tempfile.TemporaryDirectory() as folder:
 folder=Path(folder);ca_key=key();ca=certificate(ca_key,'test ca');host_key=key();host=certificate(host_key,'test host',ca,ca_key);server_key=key();server=certificate(server_key,'test phone',ca,ca_key)
 for name,obj in [('ca',ca),('server',server)]: (folder/(name+'.pem')).write_bytes(obj.public_bytes(serialization.Encoding.PEM))
 (folder/'server.key').write_bytes(server_key.private_bytes(serialization.Encoding.PEM,serialization.PrivateFormat.TraditionalOpenSSL,serialization.NoEncryption()))
 blob=struct.pack('<II',0x32505a41,1)+b'00112233-4455-6677-8899-AABBCCDDEEFF'.ljust(40,b'\0')+b'FFEEDDCC-BBAA-9988-7766-554433221100'.ljust(40,b'\0')
 for part in [host.public_bytes(serialization.Encoding.DER),host_key.private_bytes(serialization.Encoding.DER,serialization.PrivateFormat.TraditionalOpenSSL,serialization.NoEncryption()),server.public_bytes(serialization.Encoding.DER)]:blob+=struct.pack('<I',len(part))+part
 (folder/'pair.bin').write_bytes(blob)
 for cipher,tamper in [(c,False) for c in ['ECDHE-RSA-AES128-GCM-SHA256','ECDHE-RSA-AES128-SHA256','AES128-SHA256','AES128-SHA']]+[('ECDHE-RSA-AES128-GCM-SHA256',True)]:
  context=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER);context.minimum_version=ssl.TLSVersion.TLSv1_2;context.maximum_version=ssl.TLSVersion.TLSv1_2;context.set_ciphers(cipher);context.set_ecdh_curve('prime256v1');context.load_cert_chain(str(folder/'server.pem'),str(folder/'server.key'));context.load_verify_locations(str(folder/'ca.pem'));context.verify_mode=ssl.CERT_REQUIRED
  incoming=ssl.MemoryBIO();outgoing=ssl.MemoryBIO();peer=context.wrap_bio(incoming,outgoing,server_side=True)
  client=subprocess.Popen([str(ROOT/'tests/tls_interop_client.exe'),str(folder/'pair.bin')],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE)
  done=False;server_error=None;pending=b'';writes=[];result=None
  try:
   for attempt in range(256):
    kind,n=struct.unpack('<cI',exact(client.stdout,5))
    if kind==b'W':
     data=exact(client.stdout,n);writes.append(n);incoming.write(data)
     try:peer.do_handshake();done=True
     except ssl.SSLWantReadError:pass
     except ssl.SSLError as error:server_error=str(error)
     pending+=outgoing.read()
     if tamper and len(writes)==1:
      altered=bytearray(pending);offset=0;changed=False
      while offset+5<=len(altered):
       length=int.from_bytes(altered[offset+3:offset+5],'big');end=offset+5+length;at=offset+5
       if altered[offset]==22:
        while at+4<=end:
         count=int.from_bytes(altered[at+1:at+4],'big')
         if at+4+count>end:break
         if altered[at]==12:altered[at+4+count-1]^=1;changed=True;break
         at+=4+count
       offset=end
      assert changed,'No ServerKeyExchange to tamper';pending=bytes(altered)
    elif kind==b'R':
     if len(pending)>=n:client.stdin.write(b'\1'+pending[:n]);pending=pending[n:]
     else:client.stdin.write(b'\0')
     client.stdin.flush()
    elif kind==b'F':
     stage,failure,selected=struct.unpack('<3I',exact(client.stdout,12));result={'expected_success':not tamper,'client_ok':bool(n),'server_ok':done,'stage':stage,'failure':failure,'cipher':hex(selected),'server_error':server_error,'write_sizes':writes};break
    else:raise RuntimeError(kind)
   client.wait(timeout=30)
  finally:
   if client.poll() is None:client.kill()
  assert result is not None
  results.append(result)
report={'openssl':ssl.OPENSSL_VERSION,'client_sha256':hashlib.sha256((ROOT/'tests/tls_interop_client.exe').read_bytes()).hexdigest(),'uses_ephemeral_credentials':True,'hardware_tested':False,'results':results}
(ROOT/'dist/tls-interop-results.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))
assert all((r['client_ok'] and r['server_ok']) if r['expected_success'] else (not r['client_ok'] and r['stage']==10 and r['failure']==1013) for r in results),results

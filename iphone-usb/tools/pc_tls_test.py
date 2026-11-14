"""Real phone lockdown TLS, using the saved lab pair and the lab TLS core.
No pairing, services, SET_MODE or device configuration changes.
"""
from pathlib import Path
import argparse,datetime,hashlib,json,plistlib,socket,struct,subprocess,threading
from extract_host import lockdown_dirs,load_plist,pem_or_der
from read_mirror import TLS_STAGES
ROOT=Path(__file__).resolve().parents[1]
def exact(stream,n):
 data=b''
 while len(data)<n:
  chunk=stream.recv(n-len(data)) if isinstance(stream,socket.socket) else stream.read(n-len(data))
  if not chunk:raise EOFError('peer closed connection')
  data+=chunk
 return data
def mux_request(sock,request):
 data=plistlib.dumps(dict(request,ClientVersionString='iPhoneLab-PC-TLS',ProgName='iPhoneLab'))
 sock.sendall(struct.pack('<4I',len(data)+16,1,8,1)+data)
 n,version,kind,tag=struct.unpack('<4I',exact(sock,16))
 if not 16<=n<=1048576:raise ValueError('invalid mux reply size')
 return plistlib.loads(exact(sock,n-16))
def connect():return socket.create_connection(('127.0.0.1',27015),timeout=10)
def lockdown(sock,request):
 data=plistlib.dumps(dict(request,Label='iPhoneLab-PC-TLS'))
 sock.sendall(struct.pack('>I',len(data))+data)
 n=struct.unpack('>I',exact(sock,4))[0]
 if not 0<n<=65536:raise ValueError('invalid lockdown reply size')
 return plistlib.loads(exact(sock,n))
def pair_parts(path):
 b=path.read_bytes();magic,version=struct.unpack_from('<II',b)
 if (magic,version)!=(0x32505a41,1):raise ValueError('invalid saved pair')
 host=b[8:48].split(b'\0')[0].decode('ascii');buid=b[48:88].split(b'\0')[0].decode('ascii');parts=[];at=88
 for i in range(3):
  n=struct.unpack_from('<I',b,at)[0];at+=4
  if not n or at+n>len(b):raise ValueError('truncated saved pair')
  parts.append(b[at:at+n]);at+=n
 if at!=len(b):raise ValueError('extra saved pair data')
 return host,buid,parts
def run(folder,report):
 pair=folder/'AzeraIPhone.pair';host,buid,parts=pair_parts(pair)
 identities=dict(line.split('=',1) for line in (folder/'AzeraIPhone.host').read_text().splitlines() if '=' in line)
 if identities.get('HostID')!=host or identities.get('SystemBUID')!=buid:raise ValueError('saved identity and pair disagree')
 report['pair_sha256']=hashlib.sha256(pair.read_bytes()).hexdigest()
 report['stage']='device discovery'
 with connect() as discovery:devices=mux_request(discovery,{'MessageType':'ListDevices'}).get('DeviceList',[])
 usb=[d for d in devices if d['Properties'].get('ConnectionType')=='USB']
 report['usb_devices']=len(usb)
 if not usb:report['status']='phone_not_connected';return
 matches=[]
 for device in usb:
  serial=device['Properties'].get('SerialNumber','')
  for directory in lockdown_dirs():
   p=directory/(serial+'.plist')
   if not p.exists():continue
   rec=load_plist(p)
   if rec.get('HostID')==host and all(pem_or_der(rec.get(k,b''))==v for k,v in zip(('HostCertificate','HostPrivateKey','DeviceCertificate'),parts)):
    matches.append(device);break
 if len(matches)!=1:raise ValueError('connected phone does not uniquely match the saved pairing record')
 report['saved_pair_matches_pc_record']=True
 with connect() as sock:
  report['stage']='usbmux connect'
  reply=mux_request(sock,{'MessageType':'Connect','DeviceID':matches[0]['DeviceID'],'PortNumber':socket.htons(62078)})
  report['mux_result']=reply.get('Number')
  if reply.get('Number')!=0:raise RuntimeError('usbmux connect failed')
  report['stage']='QueryType';reply=lockdown(sock,{'Request':'QueryType'})
  report['query_type']=reply.get('Type');report['lockdown_error']=reply.get('Error')
  if reply.get('Type')!='com.apple.mobile.lockdown':raise RuntimeError('QueryType rejected')
  report['stage']='StartSession';reply=lockdown(sock,{'Request':'StartSession','HostID':host,'SystemBUID':buid})
  report['lockdown_error']=reply.get('Error');report['session_accepted']=bool(reply.get('SessionID'));report['tls_required']=bool(reply.get('EnableSessionSSL'))
  if reply.get('Error') or not reply.get('SessionID'):raise RuntimeError('StartSession rejected')
  if not reply.get('EnableSessionSSL'):report['status']='session_without_tls';return
  executable=ROOT/'tests/pc_tls_client.exe';report['client_sha256']=hashlib.sha256(executable.read_bytes()).hexdigest()
  report['stage']='TLS';client=subprocess.Popen([str(executable),str(pair)],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE)
  watchdog=threading.Timer(180,client.kill);watchdog.start()
  report['tls_trace']=[];report['write_sizes']=[];report['read_sizes']=[]
  try:
   for attempt in range(512):
    kind,n=struct.unpack('<cI',exact(client.stdout,5))
    if kind==b'T':
     stage,detail,cipher=struct.unpack('<3I',exact(client.stdout,n))
     row={'stage':TLS_STAGES.get(stage,stage),'failed':bool(detail&0x80000000),'detail':detail&0x7fffffff,'cipher':hex(cipher)}
     report['tls_trace'].append(row);print('TLS:',row['stage'],row['detail'],flush=True)
    elif kind==b'W':sock.sendall(exact(client.stdout,n));report['write_sizes'].append(n)
    elif kind==b'R':
     report['read_sizes'].append(n)
     try:data=exact(sock,n)
     except (OSError,EOFError) as error:
      report['receive_error']=type(error).__name__+': '+str(error);client.stdin.write(b'\0')
     else:client.stdin.write(b'\1'+data)
     client.stdin.flush()
    elif kind==b'F':
     stage,failure,cipher=struct.unpack('<3I',exact(client.stdout,12))
     report['tls']={'ok':bool(n),'stage':TLS_STAGES.get(stage,stage),'failure':failure,'cipher':hex(cipher)}
     report['status']='tls_passed' if n else 'tls_failed';break
    else:raise ValueError('invalid TLS client message')
   else:raise RuntimeError('TLS step limit')
   client.wait(timeout=10)
  finally:
   watchdog.cancel()
   if client.poll() is None:client.kill();client.wait()
def main():
 parser=argparse.ArgumentParser();parser.add_argument('--pair-dir',type=Path,default=ROOT/'dist');parser.add_argument('--output',type=Path,default=ROOT/'evidence/pc-real-phone-tls/latest.json');args=parser.parse_args()
 report={'timestamp':datetime.datetime.now(datetime.timezone.utc).isoformat(),'real_phone':True,'transport':'Apple usbmux service; PC native iPhoneLab TLS core','status':'error','pairing_changed':False,'usb_mode_changed':False}
 try:run(args.pair_dir,report)
 except Exception as error:report['error']=type(error).__name__+': '+str(error)
 args.output.parent.mkdir(parents=True,exist_ok=True);args.output.write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8');print(json.dumps(report,indent=2))
 return 0 if report['status']=='tls_passed' else 1
if __name__=='__main__':raise SystemExit(main())

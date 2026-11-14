"""Compile the production TLS core and mutually authenticate to the live iOS VM."""
from pathlib import Path
import hashlib,json,re,struct,subprocess,threading,time
ROOT=Path(__file__).resolve().parents[1];HERE=ROOT/'integration-lab'
meta=json.loads(Path('D:/AzeraEmulators/ios-pairing/session.json').read_text())
def windows(path):return Path(path.replace('/mnt/d/','D:/',1))
folder=windows(meta['run']);pair=folder/'identity/AzeraIPhone.pair';assert pair.is_file()
run=folder/('tls-'+str(time.time_ns()));run.mkdir()
source=ROOT/'iphone-usb/tests/pc_tls_client.c';exe=run/'pc-tls-client.exe'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
pins={}
def tree(p):
    p=p.resolve()
    if str(p) in pins:return
    pins[str(p)]=sha(p)
    for include in re.findall(r'^#include "([^"]+)"',p.read_text(encoding='utf-8'),re.M):tree(p.parent/include)
tree(source)
subprocess.run([str(ROOT/'analysis/collector-tools/ziglang/zig.exe'),'cc','-O2',str(source),'-ladvapi32','-o',str(exe)],check=True)
peer=None;client=None;watchdog=None
report={'passed':False,'started':time.time(),'physicalPhoneTested':False,'ARMTested':False,
    'scope':'Freshly compiled production C TLS core with Windows CryptoAPI randomness, mutual TLS to the live virtual iPhone through isolated usbmuxd. No CE/ARM execution, physical USB or application-data exchange is claimed.',
    'pairSHA256':sha(pair),'clientSHA256':sha(exe),'tlsSourcesSHA256':{str(Path(p).relative_to(ROOT)).replace('\\','/'):value for p,value in pins.items()},
    'producerSHA256':sha(Path(__file__)),'peerSHA256':sha(HERE/'ios-lockdown-stream.py'),'trace':[],'reads':[],'writes':[]}
def exact(stream,n):
    data=b''
    while len(data)<n:
        chunk=stream.read(n-len(data))
        if not chunk:raise EOFError('TLS client ended early')
        data+=chunk
    return data
def request(**args):
    peer.stdin.write(json.dumps(args)+'\n');peer.stdin.flush();reply=json.loads(peer.stdout.readline())
    if 'error' in reply:raise RuntimeError(reply['error'])
    return reply
try:
    peer=subprocess.Popen(['wsl','-d','VPhoneLab','--exec','python3','/mnt/c/Users/Matteo/Desktop/AzeraHeadunit/integration-lab/ios-lockdown-stream.py'],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,bufsize=1)
    ready=peer.stdout.readline()
    if not ready:raise RuntimeError('Lockdown stream did not become ready: '+peer.stderr.read())
    report['session']=json.loads(ready);assert report['session']['ready']
    client=subprocess.Popen([str(exe),str(pair)],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE)
    watchdog=threading.Timer(180,client.kill);watchdog.start()
    for attempt in range(512):
        kind,n=struct.unpack('<cI',exact(client.stdout,5))
        if kind==b'T':
            stage,detail,cipher=struct.unpack('<3I',exact(client.stdout,n));report['trace'].append({'stage':stage,'detail':detail,'cipher':hex(cipher)})
        elif kind==b'W':
            data=exact(client.stdout,n);assert request(op='write',data=data.hex())['written']==n;report['writes'].append(n)
        elif kind==b'R':
            report['reads'].append(n)
            try:data=bytes.fromhex(request(op='read',length=n)['data']);assert len(data)==n
            except Exception as error:
                report['receiveError']=str(error);client.stdin.write(b'\0')
            else:client.stdin.write(b'\1'+data)
            client.stdin.flush()
        elif kind==b'F':
            stage,failure,cipher=struct.unpack('<3I',exact(client.stdout,12));report['tls']={'ok':bool(n),'stage':stage,'failure':failure,'cipher':hex(cipher)};break
        else:raise ValueError('Unexpected TLS BIO message')
    else:raise RuntimeError('TLS message limit')
    code=client.wait(timeout=10);assert code==0 and report['tls']['ok'] and report['tls']['failure']==0,report.get('tls')
    report['passed']=True
except Exception as error:report['error']=type(error).__name__+': '+str(error)
finally:
    if watchdog:watchdog.cancel()
    if client is not None and client.poll() is None:client.kill();client.wait(timeout=10)
    if peer is not None:
        peer.stdin.close()
        try:peer.wait(timeout=25)
        except subprocess.TimeoutExpired:peer.terminate();peer.wait(timeout=5)
    report['finished']=time.time();report['run']=str(run)
    (run/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(HERE/'ios-pc-tls-validation.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k not in ('tlsSourcesSHA256','trace','reads','writes')},indent=2))
if not report['passed']:raise SystemExit(1)

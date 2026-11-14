"""Private lab usbmuxd -> live lockdown TLS byte stream. No TLS implementation."""
from pathlib import Path
import importlib.util,json,os,plistlib,struct,sys
meta=json.loads(Path('/mnt/d/AzeraEmulators/ios-pairing/session.json').read_text())
assert Path('/proc/'+str(meta['pid'])+'/stat').read_text().split()[21]==meta['startTicks']
os.environ['USBMUXD_SOCKET_ADDRESS']='UNIX:'+meta['socket'];os.environ['USBMUXD_SOCKET']=meta['socket']
source='/opt/vphone/src/vphone-linux/tools/usbmux-connect.py'
spec=importlib.util.spec_from_file_location('mux',source);module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
devices=module._list_with_library();assert len(devices)==1 and devices[0][2]==meta['udid'] and devices[0][1]==0x12a8
record=plistlib.loads((Path(meta['config'])/(meta['udid']+'.plist')).read_bytes())
sock=module.connect(devices[0][0],62078);sock.settimeout(20)
def exact(n):
    data=bytearray()
    while len(data)<n:
        chunk=sock.recv(n-len(data))
        if not chunk:raise EOFError('Live lockdown closed its socket')
        data.extend(chunk)
    return bytes(data)
def lockdown(request):
    data=plistlib.dumps(dict(request,Label='Azera-virtual-TLS-lab'))
    sock.sendall(struct.pack('>I',len(data))+data);size=struct.unpack('>I',exact(4))[0]
    assert 0<size<=65536
    return plistlib.loads(exact(size))
try:
    query=lockdown({'Request':'QueryType'});assert query.get('Type')=='com.apple.mobile.lockdown'
    session=lockdown({'Request':'StartSession','HostID':record['HostID'],'SystemBUID':record['SystemBUID']})
    assert not session.get('Error') and session.get('SessionID') and session.get('EnableSessionSSL'),session.get('Error')
    print(json.dumps({'ready':True,'sessionAccepted':True,'tlsRequired':True,'queryType':query['Type']}),flush=True)
    for index,line in enumerate(sys.stdin):
        try:
            assert index<512
            request=json.loads(line)
            if request['op']=='write':
                data=bytes.fromhex(request['data']);assert 0<len(data)<=32768;sock.sendall(data);reply={'written':len(data)}
            elif request['op']=='read':
                n=request['length'];assert 0<n<=32768;reply={'data':exact(n).hex()}
            else:raise ValueError('Unknown TLS stream request')
            print(json.dumps(reply),flush=True)
        except Exception as error:print(json.dumps({'error':type(error).__name__+': '+str(error)}),flush=True);break
finally:sock.close()

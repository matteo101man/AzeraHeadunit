"""Own a loopback USB/IP + isolated usbmuxd session for this virtual phone only.

Does not pair automatically. Clients must use the recorded socket and UDID.
No global daemon, pairing directory, physical USB device or VM is stopped.
"""
from pathlib import Path
import importlib.util,json,os,re,subprocess,sys,time
os.umask(0o077)
ROOT=Path('/mnt/d/AzeraEmulators/ios-pairing');ROOT.mkdir(exist_ok=True)
run=ROOT/str(time.time_ns());run.mkdir()
private=Path('/opt/vphone/azera-pairing')/run.name;private.mkdir(parents=True,mode=0o700)
meta=json.loads(Path('/mnt/d/AzeraEmulators/ios-usb-session.json').read_text())
bridge=None;daemon=None;port=None;error=None;session=None
def command(args,**kw):return subprocess.run(args,capture_output=True,text=True,check=True,timeout=20,**kw).stdout
def ready(proc,label):
    if proc.poll() is not None:raise RuntimeError(label+' exited early; see '+str(run))
def ports():return command(['usbip','port'])
def owned_port(observed):
    for match in re.finditer(r'(?ms)^Port (\d+):(?:(?!^Port ).)*',observed):
        if 'usbip://127.0.0.1:3240/1-1' in match[0] and '(05ac:12a8)' in match[0]:return match[1]
    return None
try:
    assert 'Port in Use' not in ports(),'An existing USB/IP attachment is present; do not touch it'
    # Refuse an occupied listener rather than replacing it.
    import socket
    check=socket.socket();check.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1);check.bind(('127.0.0.1',3240));check.close()
    log=(run/'usbip.log').open('w')
    # usbmuxd keeps idle bulk IN URBs pending. Match the existing iOS lab's
    # 1800s virtual-host lifetime instead of expiring those URBs after 30s.
    bridge=subprocess.Popen([sys.executable,'/opt/vphone/src/vphone-linux/tools/vusb-usbip.py',meta['socket'],'--host','127.0.0.1'],stdout=log,stderr=subprocess.STDOUT,env=dict(os.environ,VUSB_URB_TIMEOUT='1800'))
    deadline=time.monotonic()+30
    while time.monotonic()<deadline:
        ready(bridge,'Virtual USB exporter')
        if 'USB/IP listening on 127.0.0.1:3240' in (run/'usbip.log').read_text():break
        time.sleep(.2)
    else:raise TimeoutError('Exporter did not discover the live iOS device')
    command(['usbip','attach','-r','127.0.0.1','-b','1-1'])
    deadline=time.monotonic()+20
    while time.monotonic()<deadline:
        ready(bridge,'Virtual USB exporter');observed=ports();(run/'ports.txt').write_text(observed)
        candidate=owned_port(observed)
        if candidate:port=candidate;break
        time.sleep(.2)
    else:raise TimeoutError('Unable to identify the owned virtual port after enumeration')
    sock=private/'usbmuxd.sock';config=private/'config';config.mkdir(mode=0o700)
    binary='/opt/vphone/src/vphone-linux/.build/usbmuxd-32k/usbmuxd'
    daemon=subprocess.Popen([binary,'-f','-p','-n','-U','root','-C',str(config),'-S',str(sock),'-P',str(private/'pid'),'-l',str(run/'usbmuxd.log')],stdout=(run/'daemon.log').open('w'),stderr=subprocess.STDOUT)
    os.environ['USBMUXD_SOCKET_ADDRESS']='UNIX:'+str(sock)
    os.environ['USBMUXD_SOCKET']=str(sock)
    source='/opt/vphone/src/vphone-linux/tools/usbmux-connect.py'
    spec=importlib.util.spec_from_file_location('mux',source);module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
    deadline=time.monotonic()+30
    while time.monotonic()<deadline:
        ready(bridge,'Virtual USB exporter');ready(daemon,'Private usbmuxd')
        if sock.exists():
            devices=module._list_with_library()
            if devices:
                assert len(devices)==1 and devices[0][1]==0x12a8,'Unexpected device inventory'
                handle,pid,udid=devices[0];break
        time.sleep(.3)
    else:raise TimeoutError('Private usbmuxd did not see the VM')
    session={'pid':os.getpid(),'startTicks':Path('/proc/self/stat').read_text().split()[21],'created':time.time(),
        'run':str(run),'private':str(private),'socket':str(sock),'config':str(config),'udid':udid,
        'port':port,'exporterPID':bridge.pid,'daemonPID':daemon.pid,'physicalUSBTested':False}
    (ROOT/'session.json').write_text(json.dumps(session,indent=2)+'\n')
    print('Private virtual-iPhone pairing transport ready; '+str(run),flush=True)
    deadline=time.monotonic()+1800
    while time.monotonic()<deadline and not (run/'STOP').exists():
        ready(bridge,'Virtual USB exporter');ready(daemon,'Private usbmuxd');time.sleep(.3)
except Exception as exc:error=type(exc).__name__+': '+str(exc)
finally:
    if daemon is not None and daemon.poll() is None:
        daemon.terminate()
        try:daemon.wait(timeout=8)
        except subprocess.TimeoutExpired:daemon.kill();daemon.wait(timeout=5)
    detached=False
    if port is not None:
        observed=ports()
        if owned_port(observed)==port:
            command(['usbip','detach','-p',port]);detached=True
    if bridge is not None and bridge.poll() is None:
        bridge.terminate()
        try:bridge.wait(timeout=8)
        except subprocess.TimeoutExpired:bridge.kill();bridge.wait(timeout=5)
    result={'terminal':True,'error':error,'ready':session is not None,'ownedPortDetached':detached,
            'finished':time.time(),'physicalUSBTested':False}
    (run/'terminal.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result),flush=True)
if error:raise SystemExit(error)

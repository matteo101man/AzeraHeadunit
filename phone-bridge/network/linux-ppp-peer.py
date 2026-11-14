"""Private-namespace pppd peer for a disposable CE boot; no external routing."""
from pathlib import Path
import errno,json,os,pty,select,socket,subprocess,sys,time,tty

share=Path(sys.argv[1]).resolve()
assert share.is_dir() and share.name=='share'
assert os.readlink('/proc/self/ns/net')!=os.readlink('/proc/1/ns/net'),'Use unshare -n'
def atomic(name,data):
    tmp=share/(name+'.tmp');tmp.write_bytes(data);tmp.replace(share/name)
master,slave=pty.openpty();tty.setraw(slave);os.set_blocking(master,False)
log=(share/'linux-pppd.log').open('wb')
command=['/usr/sbin/pppd',os.ttyname(slave),'115200','local','noauth','nodetach','debug',
         'logfd','2','nodefaultroute','noproxyarp','noipdefault','novj','novjccomp',
         'noccp','nobsdcomp','nodeflate','noipv6','silent','ifname','azn0','lcp-max-terminate','1','lcp-restart','1',
         'ip-up-script','/bin/true','ip-down-script','/bin/true',
         'ms-dns','10.77.0.1','10.77.0.1:10.77.0.2']
process=subprocess.Popen(command,stdin=subprocess.DEVNULL,stdout=log,stderr=log)
udp=socket.socket(socket.AF_INET,socket.SOCK_DGRAM);udp.bind(('0.0.0.0',45123));udp.setblocking(False)
start=time.monotonic();tx=rx=sent=received=echoed=0;pending=bytearray();error=None
atomic('linux-ready.json',json.dumps(dict(pid=os.getpid(),pppdPID=process.pid,namespace=os.readlink('/proc/self/ns/net'),command=command)).encode())
try:
    while time.monotonic()-start<170 and not (share/'linux-stop').exists():
        if process.poll() is not None:break
        path=share/f'ppp-tx-{tx:08x}.bin'
        if path.exists():
            data=path.read_bytes();assert 0<len(data)<=512
            pending.extend(data);path.unlink();tx+=1
        if pending:
            try:n=os.write(master,pending)
            except BlockingIOError:n=0
            if n:sent+=n;del pending[:n]
        ready,_,_=select.select([master,udp],[],[],0.002)
        if master in ready:
            try:data=os.read(master,4096)
            except OSError as exc:
                if exc.errno==errno.EIO:break
                raise
            if data:
                atomic(f'ppp-rx-{rx:08x}.bin',data);rx+=1;received+=len(data)
        if udp in ready:
            data,address=udp.recvfrom(2048)
            if address[0]=='10.77.0.2' and data==b'Azera PPP UDP proof':
                udp.sendto(data,address);echoed+=1
except Exception as exc:
    error=repr(exc)
finally:
    if process.poll() is None:
        process.terminate()
        try:process.wait(timeout=5)
        except subprocess.TimeoutExpired:process.kill();process.wait(timeout=5)
    interfaces=subprocess.run(['ip','-j','addr'],capture_output=True,text=True)
    udp.close();os.close(master);os.close(slave);log.close()
    atomic('linux-result.json',json.dumps(dict(exitCode=process.returncode,error=error,txFiles=tx,rxFiles=rx,
        bytesToPPP=sent,bytesFromPPP=received,echoed=echoed,elapsedSeconds=time.monotonic()-start,
        namespace=os.readlink('/proc/self/ns/net'),interfacesAfterStop=json.loads(interfaces.stdout or '[]'))).encode())
if error:raise SystemExit(error)

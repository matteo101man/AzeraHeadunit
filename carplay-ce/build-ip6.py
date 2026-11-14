"""Build bounded IPv6/TCP/UDP lwIP backend for CE ARM, without a hosted libc."""
from pathlib import Path
import hashlib,json,subprocess,sys
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;LWIP=HERE/'third_party/lwip';OUT=HERE/'build/ip6';OUT.mkdir(parents=True,exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
core=['init','def','inet_chksum','ip','mem','memp','netif','pbuf','stats','sys','tcp','tcp_in','tcp_out','timeouts','udp']
ip6=['ethip6','icmp6','ip6','ip6_addr','mld6','nd6']
files=[LWIP/'src/core'/(name+'.c') for name in core]+[LWIP/'src/core/ipv6'/(name+'.c') for name in ip6]+[LWIP/'src/netif/ethernet.c',HERE/'ip6.c',HERE/'ip6-port/memory.c']
inputs=files+list((LWIP/'src/include').rglob('*.h'))+list((HERE/'ip6-port').rglob('*.h'))+[HERE/'ip6.h',LWIP/'COPYING',Path(__file__)]
pins={str(p.relative_to(ROOT)):sha(p) for p in inputs}
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
common=[zig,'cc','-target','arm-freestanding-eabi','-mcpu=arm7tdmi','-marm','-O1','-ffreestanding','-fshort-wchar','-fno-builtin','-fno-pic','-fno-stack-protector','-fno-unwind-tables','-fno-asynchronous-unwind-tables','-I'+str(HERE/'ip6-port'),'-I'+str(LWIP/'src/include')]
objects=[]
for i,path in enumerate(files):
 obj=OUT/(str(i)+'-'+path.stem+'.o');r=subprocess.run([str(x) for x in common+['-c',path,'-o',obj]],capture_output=True)
 if r.returncode:raise RuntimeError(str(path)+'\n'+r.stderr.decode(errors='replace'))
 objects.append(obj)
archive=OUT/'libazera-ip6.a';subprocess.run([str(zig),'ar','rcs',str(archive),*[str(p) for p in objects]],check=True)
commit=subprocess.check_output(['git','-C',str(LWIP),'rev-parse','HEAD'],text=True).strip();assert commit=='77dcd25a72509eb83f72b033d219b1d40cd8eb95'
assert not subprocess.check_output(['git','-C',str(LWIP),'status','--porcelain'],text=True).strip(),'Upstream source modified'
report=dict(passed=True,compiledARM=True,lwipVersion='2.2.1',upstream='https://github.com/lwip-tcpip/lwip',upstreamCommit=commit,sourceSHA256=pins,archive=str(archive),archiveSHA256=sha(archive),objectCount=len(objects),IPv6=True,TCP=True,UDP=True,NO_SYS=True,OSSocketShim=False,physicalPhoneTested=False)
(OUT/'build.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))

"""Execute the firmware service with cooperative fibers and explicit SDK fixtures."""
from pathlib import Path
import ctypes,hashlib,json,subprocess,time
ROOT=Path(__file__).resolve().parents[2];HERE=Path(__file__).resolve().parent
out=HERE/'service-tests'/str(time.time_ns());out.mkdir(parents=True)
fixture=HERE/'network-service-fixture.h'
for name in ['freertos/FreeRTOS.h','freertos/task.h','esp_netif.h','lwip/tcpip.h','lwip/ip4_addr.h','lwip/lwip_napt.h','netif/ppp/pppos.h']:
    path=out/'include'/name;path.parent.mkdir(parents=True,exist_ok=True);path.write_text('#include "'+fixture.as_posix()+'"\n')
source=HERE/'network-service-test.c';dll=out/'network-service.dll';zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
subprocess.run([str(zig),'cc','-shared','-O1','-I'+str(out/'include'),'-I'+str(HERE),'-I'+str(HERE.parent/'shared'),'-I'+str(HERE.parent/'firmware/main'),str(source),'-o',str(dll)],check=True)
lib=ctypes.CDLL(str(dll));lib.Run.restype=ctypes.c_uint
result=lib.Run();assert result==0,('network service fixture line',result)
files=[source,fixture,HERE/'firmware/main/network_service.c',HERE/'firmware/main/network_service.h',HERE/'usb-stream.h',HERE.parent/'shared/bridge_protocol.h',HERE.parent/'shared/wifi_control.h',Path(__file__)]
report=dict(passed=True,sourceSHA256={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in files},
 checks=['single worker initialization','idempotent session start','core-context PPP creation and addressing','station DNS offer','fragmented direct-cable preamble','PPP input forwarding','USB peek/ACK retries','NAT only on linked/up interfaces','no NAT re-enable during hangup','joined cleanup before session reuse','Wi-Fi loss faults session and disables routing','stale data rejection','USB unplug cleanup','output backpressure faults without stale NAT status','NAT cleanup when PPP is already DOWN'],
 scope='Actual firmware service executes in Windows fibers; FreeRTOS scheduling, Wi-Fi status and lwIP APIs are controlled fixtures. No Xtensa execution, real NAT packet rewriting, RF or physical USB.')
(out/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(HERE/'network-service-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

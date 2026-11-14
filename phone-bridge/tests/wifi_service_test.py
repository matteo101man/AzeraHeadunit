"""Execute production Wi-Fi worker with explicit ESP-IDF/RTOS fixtures."""
from pathlib import Path
import ctypes,hashlib,json,subprocess,time
ROOT=Path(__file__).resolve().parents[2]
out=ROOT/'phone-bridge/tests/build-wifi-service'/str(time.time_ns());out.mkdir(parents=True)
fixture=ROOT/'phone-bridge/tests/wifi_service_fixture.h'
headers=['freertos/FreeRTOS.h','freertos/task.h','freertos/queue.h','freertos/event_groups.h','esp_event.h','esp_netif.h','esp_wifi.h','esp_timer.h']
for name in headers:
    path=out/'include'/name;path.parent.mkdir(parents=True,exist_ok=True);path.write_text('#include "'+fixture.as_posix()+'"\n')
source=ROOT/'phone-bridge/tests/wifi_service_test.c';dll=out/'wifi-service.dll'
zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
subprocess.run([str(zig),'cc','-shared','-O1','-DAZERA_WIFI_LAB=1','-I'+str(out/'include'),'-I'+str(ROOT/'phone-bridge/shared'),str(source),'-o',str(dll)],check=True)
lib=ctypes.CDLL(str(dll));result=lib.Run();assert result==0,('production service fixture failed at line',result)
files=[source,fixture,Path(__file__),ROOT/'phone-bridge/firmware/main/wifi_service.c',ROOT/'phone-bridge/firmware/main/wifi_service.h',ROOT/'phone-bridge/shared/wifi_control.h',ROOT/'phone-bridge/shared/bridge_protocol.h']
report=dict(passed=True,sourceSHA256={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in files},checks=['radio off at boot','exact retries and ID collision','bounded busy rejection','bounded scan results and CRC','RAM-only WPA2/PMF configuration','connecting command rejection','got-IP status','radio stop and config erasure','late IP rejection after stop','20-second join deadline','no automatic reconnect','scan failure','stop-event timeout prevents reinitialization'],scope='Actual production C worker executes as host DLL; RTOS queues, clock, event delivery and ESP Wi-Fi APIs are fixtures. No Xtensa execution, RF, physical USB or CE integration.')
(out/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(out.parent/'validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

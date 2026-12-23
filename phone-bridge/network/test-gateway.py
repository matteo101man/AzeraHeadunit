"""Execute the firmware cloud gateway against explicit httpd/http-client/NVS/SNTP fixtures."""
from pathlib import Path
import ctypes,hashlib,json,subprocess,time
ROOT=Path(__file__).resolve().parents[2];HERE=Path(__file__).resolve().parent
out=HERE/'gateway-tests'/str(time.time_ns());out.mkdir(parents=True)
fixture=HERE/'gateway-fixture.h'
for name in ['freertos/FreeRTOS.h','freertos/task.h','freertos/queue.h','esp_event.h','esp_http_server.h','esp_http_client.h','esp_crt_bundle.h','esp_netif_sntp.h','esp_log.h','esp_timer.h','nvs.h','lwip/sockets.h']:
    path=out/'include'/name;path.parent.mkdir(parents=True,exist_ok=True);path.write_text('#include "'+fixture.as_posix()+'"\n')
source=HERE/'gateway-test.c';dll=out/'gateway.dll';zig=ROOT/'analysis/collector-tools/ziglang/zig.exe'
subprocess.run([str(zig),'cc','-shared','-O1','-Wall','-Werror','-Wno-unused-function','-I'+str(out/'include'),'-I'+str(HERE),'-I'+str(HERE.parent/'shared'),'-I'+str(HERE.parent/'firmware/main'),'-I'+str(HERE/'firmware/main'),str(source),'-o',str(dll),'-lws2_32'],check=True)
lib=ctypes.CDLL(str(dll));lib.Run.restype=ctypes.c_uint
result=lib.Run();assert result==0,('gateway fixture line',result)
files=[source,fixture,HERE/'firmware/main/gateway.c',HERE/'firmware/main/gateway.h',HERE.parent/'firmware/main/wifi_service.h',HERE.parent/'shared/wifi_control.h',HERE.parent/'shared/bridge_protocol.h',Path(__file__)]
report=dict(passed=True,sourceSHA256={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in files},
 checks=['single worker, port 8080, wildcard GET/POST, 3 sockets with LRU purge','only PPP peer 10.77.0.2 to 10.77.0.1 accepted (IPv4 and v4-mapped IPv6)',
  'SNTP starts once, only after Wi-Fi is online','GET forwarded to https://<host>/api/<path>?<query> with X-Car-Key, certificate bundle, no redirects, 10 s I/O timeout',
  'HTTP/1.0 response with Content-Length when known, none (close-delimited) when chunked','build-time host, validated NVS override read once, invalid override ignored',
  'POST body streamed with Content-Type, receive timeouts retried','Range forwarded, 206/Content-Range and upstream errors passed through',
  'second request while busy gets 503 error=busy without upstream work, then next request accepted','radio passthrough denied before /radio',
  '/radio learns only complete 200 responses, only http:// URLs, exact match after percent-decoding','radio stream: plain TCP, no X-Car-Key, no certificate bundle, no redirects',
  'malformed, https, truncated-line, traversal, space and bad-escape stream URLs denied','failed, truncated and oversized /radio keep the previous list; empty list clears it',
  'bad paths, queries, methods, oversized uploads and malformed keys rejected','connect failure gives 502 and cleans up','120 s cap stops a stalled stream'],
 scope='Actual gateway.c executes on the host; esp_http_server, esp_http_client, FreeRTOS, NVS, SNTP and sockets are controlled fixtures. No TLS handshake, Xtensa execution, Wi-Fi or PPP traffic.')
(out/'validation.json').write_text(json.dumps(report,indent=2)+'\n');(HERE/'gateway-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

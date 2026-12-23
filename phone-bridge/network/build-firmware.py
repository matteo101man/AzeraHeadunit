"""Build and pin the separate ESP32-S3 network variant; never invokes upload."""
from pathlib import Path
import hashlib,json,re,shutil,subprocess,sys,time
ENV=sys.argv[1] if len(sys.argv)>1 else 'azera_network_n16r8'
assert ENV in ['azera_network_s3','azera_network_n16r8'],ENV
ROOT=Path(__file__).resolve().parents[2];HERE=Path(__file__).resolve().parent;PROJECT=HERE/'firmware'
sys.path.insert(0,str(ROOT/'analysis/collector-tools'));from elftools.elf.elffile import ELFFile
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
sources=[p for p in PROJECT.rglob('*') if p.is_file() and '.pio' not in p.parts and 'managed_components' not in p.parts and p.suffix in ['.c','.h','.yml','.ini','.csv']]
sources += [PROJECT/'CMakeLists.txt',PROJECT/'main/CMakeLists.txt',PROJECT/'sdkconfig.defaults',HERE/'usb-stream.h',
 HERE.parent/'firmware/main/main.c',HERE.parent/'firmware/main/wifi_service.c',HERE.parent/'firmware/main/wifi_service.h',
 HERE.parent/'shared/bridge_protocol.h',HERE.parent/'shared/wifi_control.h']
sdk=HERE.parent/'.platformio/packages/framework-espidf'
sources += [sdk/name for name in ['components/lwip/lwip/src/core/ipv4/ip4_napt.c',
 'components/lwip/lwip/src/netif/ppp/ppp.c','components/lwip/lwip/src/netif/ppp/pppos.c',
 'components/lwip/lwip/src/include/netif/ppp/ppp.h','components/esp_netif/lwip/esp_netif_lwip.c',
 'components/esp_http_server/src/httpd_sess.c','components/esp_http_client/esp_http_client.c',
 'components/bt/host/nimble/nimble/nimble/host/src/ble_gap.c']]
before={str(p.relative_to(ROOT)):sha(p) for p in sorted(set(sources))}
command=[str(HERE.parent/'.venv/Scripts/pio.exe'),'run','-d',str(PROJECT),'-e',ENV,'-j','2']
start=time.time();log=HERE/'firmware-build.log'
with log.open('w',encoding='utf-8') as output:result=subprocess.run(command,stdout=output,stderr=subprocess.STDOUT)
if result.returncode:raise SystemExit('Firmware build failed; see '+str(log))
assert all(sha(ROOT/p)==value for p,value in before.items()),'Source changed during build'
config=(PROJECT/('sdkconfig.'+ENV)).read_text()
required=['CONFIG_LWIP_PPP_SUPPORT','CONFIG_LWIP_PPP_SERVER_SUPPORT','CONFIG_LWIP_PPP_ENABLE_IPV4','CONFIG_LWIP_IP_FORWARD','CONFIG_LWIP_IPV4_NAPT','CONFIG_LWIP_CHECK_THREAD_SAFETY','CONFIG_ESPTOOLPY_FLASHSIZE_8MB',
 'CONFIG_MBEDTLS_CERTIFICATE_BUNDLE','CONFIG_ESP_HTTP_CLIENT_ENABLE_HTTPS','CONFIG_BT_NIMBLE_ROLE_CENTRAL']
for key in required:assert key+'=y' in config,key
for key in ['CONFIG_LWIP_PPP_ENABLE_IPV6','CONFIG_LWIP_PPP_VJ_HEADER_COMPRESSION','CONFIG_LWIP_PPP_PAP_SUPPORT','CONFIG_LWIP_PPP_CHAP_SUPPORT','CONFIG_ESP_TLS_INSECURE','CONFIG_ESP_TLS_SKIP_SERVER_CERT_VERIFY']:
    assert key+'=y' not in config,key
build=PROJECT/'.pio/build'/ENV;symbols=set()
with (build/'firmware.elf').open('rb') as f:
    elf=ELFFile(f);machine=elf.header['e_machine'];symbols={s.name for s in elf.get_section_by_name('.symtab').iter_symbols()}
base_symbols=['ppp_listen','pppos_input_tcpip','ip_napt_enable_netif','ip_napt_enable_no','au_service_init','au_service_command','au_service_put','au_service_peek']
# Cloud gateway (gateway.c) and Apple Media Service client (ams_client.c), see cloud/API.md.
gateway_symbols=['gateway_init','gw_handler','gw_worker','gw_serve','gw_forward','gw_open','gw_radio_learn','gw_radio_allowed','gw_poll_wifi',
 'httpd_start','httpd_req_async_handler_begin','httpd_req_async_handler_complete','httpd_sess_trigger_close','httpd_send',
 'esp_http_client_init','esp_http_client_fetch_headers','esp_crt_bundle_attach','esp_netif_sntp_init','nvs_get_str']
ams_symbols=['ams_client_init','ams_client_snapshot','ams_gap','ams_apply','ams_on_service','ams_on_characteristic','ams_on_descriptor','ams_on_write',
 'ble_gap_event_listener_register','ble_gattc_disc_svc_by_uuid','ble_gattc_disc_all_chrs','ble_gattc_disc_all_dscs','ble_gattc_write_flat']
for name in base_symbols+gateway_symbols+ams_symbols:assert name in symbols,name
symbol_addresses={}
with (build/'firmware.elf').open('rb') as f:
    for sym in ELFFile(f).get_section_by_name('.symtab').iter_symbols():
        if sym.name in gateway_symbols+ams_symbols and sym['st_info']['type']=='STT_FUNC':symbol_addresses[sym.name]=dict(address=hex(sym['st_value']),size=sym['st_size'])
text=log.read_text();ram=re.search(r'RAM:.*used (\d+) bytes from (\d+) bytes',text);flash=re.search(r'Flash:.*used (\d+) bytes from (\d+) bytes',text)
assert ram and flash,'Missing size report'
out=HERE/'dist/esp32-network';out.mkdir(parents=True,exist_ok=True)
for name in ['firmware.bin','bootloader.bin','partitions.bin']:shutil.copyfile(build/name,out/name)
report=dict(built=True,producerSHA256=sha(Path(__file__)),environment=ENV,command=command,seconds=round(time.time()-start,2),machine=machine,
 sourceSHA256=before,configSHA256=sha(PROJECT/('sdkconfig.'+ENV)),dependencyLockSHA256=sha(PROJECT/'dependencies.lock'),
 staticRAMBytes=int(ram[1]),staticRAMCapacityBytes=int(ram[2]),flashBytes=int(flash[1]),appPartitionBytes=int(flash[2]),
 requiredConfig=required,requiredSymbols=dict(network=base_symbols,gateway=gateway_symbols,ams=ams_symbols),newFunctionSymbols=symbol_addresses,
 gatewayListen='10.77.0.1:8080 (PPP peer 10.77.0.2 only)',nowPlayingUSBRequest='0x4b IN 192 bytes',cloudHostBuildDefine='AZERA_CLOUD_HOST (empty unless defined; NVS azera_gw/cloud_host overrides)',artifactSHA256={name:sha(out/name) for name in ['firmware.bin','bootloader.bin','partitions.bin']},
 elfSHA256=sha(build/'firmware.elf'),sourceUnchangedDuringBuild=True,flashed=False,physicalUSBTested=False,physicalWiFiTested=False,
 xtensaRuntimeEmulated=False,ceUSBTransportValidatedWithThisFirmware=False,natPacketForwardingVerified=False,
 tlsHandshakeVerified=False,amsWithRealIPhoneVerified=False,runtimeHeapMeasured=False,
 scope='Separate ESP32-S3 8 MiB lab variant. PPP server, sequenced USB stream, NAT, HTTP-to-HTTPS cloud gateway, SNTP and AMS now-playing client compile and link; execution fixtures are separate. No upload or headunit release change.')
(out/'build-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='sourceSHA256'},indent=2))

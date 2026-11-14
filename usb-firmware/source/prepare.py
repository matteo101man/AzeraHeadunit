from pathlib import Path
ROOT=Path(__file__).resolve().parents[2];SRC=Path(__file__).resolve().parent
common=(ROOT/'usb-collector/source/collector.c').read_text().split('static int copyone')[0]
common=common.replace('Azera-platform-backup','Azera-firmware-backup').replace('Azera USB Collector','Azera Firmware Reader')
common=common.replace('extern int CloseHandle(H);','extern int CloseHandle(H);\nextern int FlushFileBuffers(H);')
common=common.replace('static unsigned char buffer[65536],regdata[16384];','static unsigned char buffer[65536] __attribute__((aligned(32)));\nstatic unsigned char regdata[16384] __attribute__((aligned(32)));')
common=common.replace('logw(LIT("\\r\\n"));}', 'logw(LIT("\\r\\n"));if(logh!=BAD&&!FlushFileBuffers(logh))logbad=1;}')
common=common.replace('CreateFileW(p,0x40000000u,1,0,1,0x80,0)', 'CreateFileW(p,0x40000000u,1,0,1,0x80000080u,0)')
(SRC/'support.h').write_text(common)
driver=(ROOT/'Azera-platform-backup/Run00000001/Windows/moviDisk.dll').read_bytes()
(SRC/'expected-driver.h').write_text('/* Exact recovered driver bytes; identity gate, not executed. */\nstatic const unsigned char expected_driver[]={\n'+',\n'.join(','.join(str(b) for b in driver[i:i+32]) for i in range(0,len(driver),32))+'\n};\n')
build=(ROOT/'usb-collector/source/build.py').read_text().replace('collector.c','firmware.c').replace('AzeraCollector','AzeraFirmwareRead').replace('CollectorEntry','FirmwareEntry')
build=build.replace("(SRC/'firmware.c').read_text()", "((SRC/'firmware.c').read_text()+(SRC/'support.h').read_text())")
(SRC/'build.py').write_text(build)
print('Prepared CE support, exact-driver identity gate, and ARM PE builder.')

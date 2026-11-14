"""Stage the locally verified update without replacing returned logs or pairing."""
from pathlib import Path
import hashlib,json,re,shutil

ROOT=Path(__file__).resolve().parents[1]
DIST=ROOT/'dist'
FLASH=Path('E:/IPhoneLab')
PAYLOAD=DIST/'usb-mirror-probe/IPhoneLab'
EVIDENCE=ROOT/'evidence/car-tls-header-detach-20261013'
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
assert FLASH.is_dir(),FLASH
protected=[FLASH/('AzeraIPhone.'+s) for s in ('mode','pid','host','pair')]
before={p.name:sha(p) for p in protected}
assert (FLASH/'AzeraIPhone.mode').read_bytes()==b'4'
build=json.loads((DIST/'ce-build-summary.json').read_text())
for item in build:
 assert sha(DIST/item['file'])==item['sha256']
 assert item['imports_resolve_in_original_rom']
count=0
for name,binary in [('arm-test-results.json','AzeraIPhone.dll'),('mirror-arm-test-results.json','AzeraIPhone.dll'),('ui-test-results.json','AzeraIPhoneTest.exe'),('ui-mirror-test-results.json','AzeraIPhoneTest.exe')]:
 result=json.loads((DIST/name).read_text())
 assert result['binary_sha256']==sha(DIST/binary),(name,result['binary_sha256'])
 assert all(c['passed'] for c in result['cases']),name
 count+=len(result['cases'])
native=json.loads((DIST/'tls-interop-results.json').read_text())
assert native['client_sha256']==sha(ROOT/'tests/tls_interop_client.exe')
assert all(r['client_ok'] and r['server_ok'] if r['expected_success'] else not r['client_ok'] and r['failure']==1013 for r in native['results'])
arm=json.loads((DIST/'tls-arm-interop-results.json').read_text())
assert arm['binary_sha256']==sha(DIST/'AzeraIPhone.dll') and arm['server_ok'] and arm['trust']=='TLS session open'
codes=json.loads((DIST/'tls-failure-sites.json').read_text())
codes=[c for c in codes if c['code']<1000]
if not any(c['code']==8 for c in codes):codes.append({'code':8,'description':'cryptographic random provider unavailable or failed'})
for line in (ROOT/'core/tls.h').read_text(encoding='utf-8').splitlines():
 for match in re.finditer(r'ip_tls_fail\(t,(10\d\d)\)',line):codes.append({'code':int(match[1]),'source':line.strip()})
(DIST/'tls-failure-sites.json').write_text(json.dumps(codes,indent=2)+'\n')
backup=EVIDENCE/'payload-before-clienthello-ack-fix'
backup.mkdir(exist_ok=True)
PAYLOAD.mkdir(parents=True,exist_ok=True)
for item in build:
 name=item['file']
 if (FLASH/name).exists() and not (backup/name).exists():shutil.copy2(FLASH/name,backup/name)
 for target in (FLASH/name,PAYLOAD/name):
  shutil.copy2(DIST/name,target)
  assert sha(target)==item['sha256']
extras={
 'CLIENTHELLO-ACK-FIX.txt':DIST/'usb-mirror-probe/CLIENTHELLO-ACK-FIX.md',
 'TLS-RESEARCH.md':EVIDENCE/'TLS-RESEARCH.md',
 'TLS-FAILURE-CODES.json':DIST/'tls-failure-sites.json',
 'tls-interop-results.json':DIST/'tls-interop-results.json',
 'tls-arm-interop-results.json':DIST/'tls-arm-interop-results.json',
}
for name,source in extras.items():
 for folder in (FLASH,PAYLOAD):shutil.copy2(source,folder/name)
assert before=={p.name:sha(p) for p in protected}
manifest={'staged_to':str(FLASH),'hardware_tested':False,'arm_regression_cases':count,'native_tls_ciphers_passed':4,'arm_tls_cipher':'0xc02f','binaries':build,'mode_and_pairing_preserved':True,'source_sha256':{str(p.relative_to(ROOT)):sha(p) for p in [ROOT/'ce/driver.c',ROOT/'ce/diagnostic.c',ROOT/'ce/ce_abi.h',ROOT/'core/tls.h',ROOT/'core/rsa.h',ROOT/'core/p256.h',ROOT/'core/crypto.h']}}
for folder in (EVIDENCE,FLASH,PAYLOAD):(folder/'staged-clienthello-ack-fix.json').write_text(json.dumps(manifest,indent=2)+'\n')
print(json.dumps(manifest,indent=2))

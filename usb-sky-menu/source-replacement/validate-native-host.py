"""Check actual Windows host lease contention without starting an emulator."""
from pathlib import Path
import hashlib,json,subprocess,sys,types
sys.path.insert(0,str(Path(__file__).resolve().parent))   # also works under python -I
import native_host
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[1]
host=ROOT/'analysis/emulator-tools/cerf-source/build/Release/Win32'
boot=types.SimpleNamespace(HOST=host)
if sys.argv[1:]==['child']:
 sys.argv=[sys.argv[0]]
 try:native_host.prepare(boot,'unused-host-test')
 except RuntimeError as e:
  assert 'holds the host lease' in str(e),str(e)
  print('REFUSED held lease');raise SystemExit(0)
 raise AssertionError('A second runner acquired a held lease')
before=hashlib.sha256((host/'cerf.exe').read_bytes()).hexdigest()
result=native_host.prepare(boot,'unused-host-test')
assert result['reusedExistingHost'] and boot.HOST==host
assert not (HERE/'build/unused-host-test').exists()
child=subprocess.run([sys.executable,str(Path(__file__).resolve()),'child'],capture_output=True,text=True)
assert child.returncode==0 and child.stdout.strip()=='REFUSED held lease',(child.returncode,child.stdout,child.stderr)
assert hashlib.sha256((host/'cerf.exe').read_bytes()).hexdigest()==before
report={'passed':True,'scope':'Existing host selection and actual Windows exclusive-file-lease contention; no emulator started, no host cloned.',
 'helperSHA256':hashlib.sha256((HERE/'native_host.py').read_bytes()).hexdigest(),
 'producerSHA256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
 'hostSHA256':before,'caseCount':4,'cases':['default reuses installed host','no isolated host created','second process refused a held lease','installed executable unchanged']}
(HERE.parent/'GMarket-replacement-v1-candidate/native-host-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({'passed':True,'caseCount':4,'clonedHost':False}))

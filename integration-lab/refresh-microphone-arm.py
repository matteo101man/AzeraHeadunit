"""Serialize shared ARM UI builds for the microphone integration regression."""
from pathlib import Path
import hashlib,json,subprocess,sys,time
ROOT=Path(__file__).resolve().parents[1];SRC=ROOT/'usb-sky-menu/source-replacement'
OUT=ROOT/'integration-lab/microphone-arm-runs'/str(time.time_ns());OUT.mkdir(parents=True)
names=['validate-aero-ui.py','validate-phone-ui.py','validate-radio-controls-ui.py','validate-sound-ui.py','validate-wifi-ui.py','validate-phone-files.py','validate-redraw-ui.py','validate-pen-ui.py','validate-controller.py','validate.py','validate-storage-ui.py']
results=[]
for name in names:
 path=SRC/name
 if not path.is_file():raise FileNotFoundError(path)
 start=time.monotonic();r=subprocess.run([sys.executable,str(path)],capture_output=True,text=True)
 (OUT/(name+'.log')).write_text(r.stdout+r.stderr)
 results.append({'name':name,'passed':r.returncode==0,'seconds':round(time.monotonic()-start,2),'producerSHA256':hashlib.sha256(path.read_bytes()).hexdigest()})
 print(json.dumps(results[-1]),flush=True)
 if r.returncode:
  print((r.stdout+r.stderr)[-4000:]);break
report={'passed':len(results)==len(names) and all(v['passed'] for v in results),'results':results,'run':str(OUT)}
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n')
(ROOT/'integration-lab/microphone-arm-regression.json').write_text(json.dumps(report,indent=2)+'\n')
if not report['passed']:raise SystemExit(1)

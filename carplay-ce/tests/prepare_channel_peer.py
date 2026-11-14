"""Prepare isolated Linux crypto peer dependencies; no emulator is started."""
import json,subprocess
PY='/tmp/azera-channel-venv/bin/python'
def run(args):return subprocess.run(['wsl','-d','VPhoneLab','--',*args],capture_output=True,text=True)
check=run([PY,'-c',"import cryptography;assert cryptography.__version__=='46.0.3'"])
installed=bool(check.returncode)
if installed:
 r=run(['python3','-m','venv','/tmp/azera-channel-venv']);assert not r.returncode,r.stderr
 r=run([PY,'-m','pip','install','cryptography==46.0.3']);assert not r.returncode,r.stderr
check=run([PY,'-c',"import json,cryptography,sys;print(json.dumps(dict(python=sys.version,cryptography=cryptography.__version__)))"]);assert not check.returncode,check.stderr
report=dict(passed=True,distribution='VPhoneLab',python=PY,installedNow=installed,runtime=json.loads(check.stdout))
print(json.dumps(report,indent=2))

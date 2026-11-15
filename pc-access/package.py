"""Package explicit-start maintenance tools, excluding every pairing secret."""
from pathlib import Path
import hashlib,json,zipfile
HERE=Path(__file__).resolve().parent;ROOT=HERE.parent;OUT=HERE/'dist';OUT.mkdir(exist_ok=True)
names=['desktop.py','client.py','channel.py','requirements-ui.txt','Initialize-AzeraPC.ps1','Start-AzeraPC.ps1','USING-PC-ACCESS.md']
files={name:HERE/name for name in names};files['AzeraPC.exe']=HERE/'build/agent/AzeraPC.exe';files['LICENSE']=ROOT/'carplay-ce/LICENSE';files['NOTICE']=ROOT/'carplay-ce/NOTICE'
report=json.loads((HERE/'build/agent/build-validation.json').read_text());assert report['compiled'] and report['originalROMImportsVerified']
assert hashlib.sha256(files['AzeraPC.exe'].read_bytes()).hexdigest()==report['exeSHA256']
archive=OUT/'AzeraPC-maintenance.zip'
with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED) as z:
 for name,p in files.items():z.write(p,name)
manifest=dict(zipSHA256=hashlib.sha256(archive.read_bytes()).hexdigest(),files={n:hashlib.sha256(p.read_bytes()).hexdigest() for n,p in files.items()},containsCredentials=False,autoStart=False,physicalAcceptance=False)
(OUT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n');print(archive)

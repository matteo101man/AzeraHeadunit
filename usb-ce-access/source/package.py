from pathlib import Path
import zipfile,hashlib,json
ROOT=Path(__file__).resolve().parents[1];folder=ROOT/'AzeraCEAccess-v1'
files=['AzeraDesktop.exe','AzeraCEAccessInstall.exe','README.txt']
manifest={'version':1,'installed_path':r'\DiskA3\CeAccess\AzeraDesktop.exe','files':{n:{'bytes':(folder/n).stat().st_size,'sha256':hashlib.sha256((folder/n).read_bytes()).hexdigest()} for n in files}}
(folder/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
archive=ROOT/'AzeraCEAccess-v1-USB.zip'
with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED) as z:
 for n in files+['manifest.json']:z.write(folder/n,f'AzeraCEAccess-v1/{n}')
report={'archive':str(archive.resolve()),'bytes':archive.stat().st_size,'sha256':hashlib.sha256(archive.read_bytes()).hexdigest(),'manifest':manifest,'physical_device_tested':False}
(ROOT/'package-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))

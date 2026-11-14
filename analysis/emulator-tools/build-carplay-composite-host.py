"""Separate composite MUSB host; preserve all six existing emulator executables."""
from pathlib import Path
import hashlib,json,shutil,subprocess
HERE=Path(__file__).resolve().parent;LAB=HERE/'carplay-composite-usb';SOURCE=HERE/'carplay-composite-source';OUT=HERE/'carplay-composite-host';OBJ=HERE/'carplay-composite-obj'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
others={name:HERE/path for name,path in {'normal':'cerf-source/build/Release/Win32/cerf.exe','microphone':'microphone-host/cerf.exe','radio':'radio-host/cerf.exe','brightness':'brightness-host/cerf.exe','vehicle':'vehicle-host/cerf.exe','carplay':'carplay-host/cerf.exe'}.items()}
before={name:sha(path) for name,path in others.items()}
model_path=LAB/'build/validation.json';model=json.loads(model_path.read_text());assert model['passed'] and model['baselineChecks']==4410 and model['compositeChecks']>=1002
for name,digest in model['sourceSHA256'].items():assert sha(HERE.parents[1]/name)==digest,name
if not SOURCE.exists():
 SOURCE.mkdir()
 for directory in ('cerf','third_party','bundled'):shutil.copytree(HERE/'cerf-source'/directory,SOURCE/directory,ignore=shutil.ignore_patterns('build','.vs','*.obj','*.pdb'))
 for name in ('cerf.sln','LICENSE','THIRD_PARTY_NOTICES.md'):shutil.copyfile(HERE/'cerf-source'/name,SOURCE/name)
target=SOURCE/'cerf/socs/omap3530'
for src,dst in [('musb_host.cpp','omap3530_musb.cpp'),('musb_ep0.h','azera_carplay_musb_ep0.h'),('descriptors.h','descriptors.h')]:shutil.copyfile(LAB/src,target/dst)
inputs=[Path(__file__),LAB/'musb_host.cpp',LAB/'musb_ep0.h',LAB/'descriptors.h',model_path];pins={str(p.relative_to(HERE)):sha(p) for p in inputs}
vswhere=Path('C:/Program Files (x86)/Microsoft Visual Studio/Installer/vswhere.exe')
msbuild=subprocess.check_output([str(vswhere),'-latest','-products','*','-requires','Microsoft.Component.MSBuild','-find','MSBuild/**/Bin/MSBuild.exe'],text=True).strip().splitlines()[0]
args=[msbuild,str(SOURCE/'cerf.sln'),'/m:4','/p:Configuration=Release','/p:Platform=Win32','/p:PlatformToolset=v143','/p:CerfOffline=true','/p:VcpkgEnabled=false','/p:VcpkgEnableManifest=false','/p:VcpkgManifestInstall=false','/p:UseMultiToolTask=true','/p:MultiProcMaxCount=8','/p:EnforceProcessCountAcrossBuilds=true',f'/p:OutDir={OUT}\\',f'/p:IntDir={OBJ}\\','/verbosity:minimal','/p:CerfExtraDefines=CERF_AZERA_OAT']
OUT.mkdir(exist_ok=True)
with (OUT/'build-console.txt').open('w') as console:result=subprocess.run(args,stdout=console,stderr=subprocess.STDOUT)
if result.returncode:
 print((OUT/'build-console.txt').read_text(errors='replace')[-7000:]);raise RuntimeError('Private USB host build failed')
assert all(sha(HERE/name)==value for name,value in pins.items()) and all(sha(others[name])==value for name,value in before.items())
shutil.copyfile(HERE/'cerf-source/build/Release/Win32/db.json',OUT/'db.json')
report=dict(passed=True,privateHost=str(OUT/'cerf.exe'),privateHostSHA256=sha(OUT/'cerf.exe'),inputSHA256=pins,otherHostsUnchanged=True,otherHostSHA256=before,syntheticUSBDevice=True,compositeControlVerb=11,simultaneousIAP2AndNCMModel=True,originalHCDEnumerationTested=False,nativeCompositeReceiverTested=False)
(OUT/'build-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['inputSHA256','otherHostSHA256']},indent=2))

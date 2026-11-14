"""Build an isolated, nonzero synthetic ADC host without changing other hosts."""
from pathlib import Path
import hashlib,json,shutil,subprocess
HERE=Path(__file__).resolve().parent
SOURCE=HERE/'microphone-source';OUT=HERE/'microphone-host';OBJ=HERE/'microphone-obj'
digest=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
others={name:HERE/path for name,path in {
 'normal':'cerf-source/build/Release/Win32/cerf.exe','radio':'radio-host/cerf.exe',
 'brightness':'brightness-host/cerf.exe','vehicle':'vehicle-host/cerf.exe'}.items()}
before={name:digest(path) for name,path in others.items()}
if not SOURCE.exists():
 SOURCE.mkdir()
 for directory in ('cerf','third_party','bundled'):
  shutil.copytree(HERE/'cerf-source'/directory,SOURCE/directory,ignore=shutil.ignore_patterns('build','.vs','*.obj','*.pdb'))
 for name in ('cerf.sln','LICENSE','THIRD_PARTY_NOTICES.md'):
  shutil.copyfile(HERE/'cerf-source'/name,SOURCE/name)
 path=SOURCE/'cerf/socs/omap3530/omap3530_sdma_base.cpp'
 text=path.read_text();old='std::memset(bytes + (second ? 0x2080u : 0u), 0, 0x2080u);'
 assert text.count(old)==1
 text=text.replace(old,'''// Isolated fixture only: 8192/-8192 square-wave ADC words.
        // Both 16-bit halves carry the same sample; never opens a host mic.
        auto* half = bytes + (second ? 0x2080u : 0u);
        for (uint32_t word = 0; word < 0x2080u / 4u; ++word) {
            const uint16_t sample = (word / 32u) % 2u ? 0xE000u : 0x2000u;
            half[word * 4u] = half[word * 4u + 2u] = static_cast<uint8_t>(sample);
            half[word * 4u + 1u] = half[word * 4u + 3u] = static_cast<uint8_t>(sample >> 8);
        }''')
 path.write_text(text)
 path=SOURCE/'cerf/socs/omap3530/omap3530_sdma.cpp'
 text=path.read_text().replace('SYNTHETIC zero ADC input enabled;','SYNTHETIC square ADC 8192 input enabled;').replace('delivered zero ADC half','delivered square ADC 8192 half')
 path.write_text(text)
def source_hashes():
 return {str(p.relative_to(HERE)).replace('\\','/'):digest(p) for p in sorted(SOURCE.rglob('*')) if p.is_file()}
sources=source_hashes();producer=digest(Path(__file__))
vswhere=Path('C:/Program Files (x86)/Microsoft Visual Studio/Installer/vswhere.exe')
msbuild=subprocess.check_output([str(vswhere),'-latest','-products','*','-requires','Microsoft.Component.MSBuild','-find','MSBuild/**/Bin/MSBuild.exe'],text=True).strip().splitlines()[0]
args=[msbuild,str(SOURCE/'cerf.sln'),'/m:4','/p:Configuration=Release','/p:Platform=Win32','/p:PlatformToolset=v143','/p:CerfOffline=true','/p:VcpkgEnabled=false','/p:VcpkgEnableManifest=false','/p:VcpkgManifestInstall=false','/p:UseMultiToolTask=true','/p:MultiProcMaxCount=8','/p:EnforceProcessCountAcrossBuilds=true',f'/p:OutDir={OUT}\\',f'/p:IntDir={OBJ}\\','/verbosity:minimal']
args.append('/p:CerfExtraDefines=CERF_AZERA_OAT')
OUT.mkdir(exist_ok=True)
with (OUT/'build-console.txt').open('w') as console:
 result=subprocess.run(args,stdout=console,stderr=subprocess.STDOUT)
if result.returncode:
 print((OUT/'build-console.txt').read_text()[-12000:])
 raise RuntimeError('Private microphone host build failed; see build-console.txt')
assert source_hashes()==sources and digest(Path(__file__))==producer
assert all(digest(others[name])==value for name,value in before.items())
shutil.copyfile(HERE/'cerf-source/build/Release/Win32/db.json',OUT/'db.json')
report={'passed':True,'privateHost':str(OUT/'cerf.exe'),'privateHostSHA256':digest(OUT/'cerf.exe'),'producerSHA256':producer,
 'sourceFilesSHA256':sources,'otherHostsUnchanged':True,'otherHostSHA256':before,
 'scope':'Isolated synthetic ADC square wave amplitude 8192, both halves of each McBSP word; only recognized original-ROM DMA descriptor; no host microphone, vehicle or production emulator mutation.'}
(OUT/'build-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','privateHostSHA256','otherHostsUnchanged')}))

"""Build an isolated clock-corrected emulator on D:, preserving every existing host."""
from pathlib import Path
import hashlib,json,shutil,subprocess
ROOT=Path(__file__).resolve().parents[2];TOOLS=ROOT/'analysis/emulator-tools';BASE=TOOLS/'cerf-source';SOURCE=Path('D:/AzeraEmulators/carplay-audio-source');OUT=Path('D:/AzeraEmulators/carplay-audio-host');OBJ=Path('D:/AzeraEmulators/carplay-audio-obj');BUILD=ROOT/'carplay-ce/build/audio-clock-host';BUILD.mkdir(parents=True,exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();originals={}
for name in ['cerf-source/build/Release/Win32','microphone-host','radio-host','brightness-host','vehicle-host','carplay-host','carplay-composite-host']:
 p=TOOLS/name/'cerf.exe'
 if p.exists():originals[str(p)]=sha(p)
evidence=ROOT/'carplay-ce/build/audio-clock-tests/validation.json';clock=json.loads(evidence.read_text(encoding='utf-8'));assert clock['passed'] and clock['originalARMExecuted'] and clock['nominalPCMRate']==44100
for n,h in clock['sourceSHA256'].items():assert sha(ROOT/n)==h,n
if not SOURCE.exists():
 SOURCE.mkdir(parents=True)
 for folder in ['cerf','third_party','bundled']:shutil.copytree(BASE/folder,SOURCE/folder,ignore=shutil.ignore_patterns('build','.vs','*.obj','*.pdb'))
 for name in ['cerf.sln','LICENSE','THIRD_PARTY_NOTICES.md']:shutil.copyfile(BASE/name,SOURCE/name)
project=BASE/'cerf/cerf.vcxproj';project_text=project.read_text(encoding='utf-8').replace('..\\..\\vcpkg',(TOOLS/'vcpkg').as_posix());(SOURCE/'cerf/cerf.vcxproj').write_text(project_text,encoding='utf-8')
folder=SOURCE/'cerf/socs/omap3530';inputs=[Path(__file__),project,evidence,ROOT/'carplay-ce/tests/azera-audio-clock.h'];profile=ROOT/'carplay-ce/tests/azera-audio-clock.h';shutil.copyfile(profile,folder/profile.name)
def change(s,a,b):assert s.count(a)==1,(a,s.count(a));return s.replace(a,b)
header=BASE/'cerf/socs/omap3530/omap3530_audio_player.h';s=header.read_text(encoding='utf-8');inputs.append(header)
s=change(s,'std::mutex  mtx_;','mutable std::mutex  mtx_;')
s=change(s,'    bool ShouldRegister() override;','    void OnSerialConfig(uint32_t spcr2, const uint32_t regs[5]);\n    bool ShouldRegister() override;')
s=change(s,'    bool     active_     = false;','    bool     active_     = false;\n    bool     serial_tx_  = false;\n    uint32_t nominal_pcm_hz_ = 0;\n    uint32_t element_bytes_ = 0;\n    uint32_t serial_regs_[5]{};')
(folder/header.name).write_text(s,encoding='utf-8')
player=BASE/'cerf/socs/omap3530/omap3530_audio_player.cpp';s=player.read_text(encoding='utf-8');inputs.append(player);s=change(s,'#include "twl4030.h"','#include "twl4030.h"\n#include "azera-audio-clock.h"')
anchor='void Omap3530AudioPlayer::OnShutdown() {'
method='''void Omap3530AudioPlayer::OnSerialConfig(uint32_t spcr2, const uint32_t regs[5]) {
    bool start=false, stop=false;
    { std::lock_guard<std::mutex> lk(mtx_);
      const bool enabled=(spcr2&1u)!=0u;
      start=active_ && enabled && !serial_tx_;
      stop=active_ && !enabled && serial_tx_;
      serial_tx_=enabled;
      for(unsigned i=0;i<5;i++) serial_regs_[i]=regs[i];
      nominal_pcm_hz_=AzeraAudioPcmRate(regs,element_bytes_);
    }
    if(stop) sink_.Post(kMsgStop);
    if(start) sink_.Post(kMsgStart);
}

'''
s=change(s,anchor,method+anchor)
s=change(s,'        active_     = true;','        active_     = true;\n        element_bytes_=s.element_size; nominal_pcm_hz_=AzeraAudioPcmRate(serial_regs_,element_bytes_);')
s=change(s,'    sink_.Post(kMsgStart);\n    return true;','    { std::lock_guard<std::mutex> lk(mtx_); if(serial_tx_) sink_.Post(kMsgStart); }\n    return true;')
s=change(s,'        seq_  = 0;','        if(!active_ || !serial_tx_) return;\n        LOG(Periph, "[Azera-Audio-Clock] SRGR1=%08X SRGR2=%08X PCR=%08X XCR1=%08X XCR2=%08X nominal=%u page=%u count=%u\\n",serial_regs_[0],serial_regs_[1],serial_regs_[2],serial_regs_[3],serial_regs_[4],nominal_pcm_hz_,page_bytes_,page_count_);\n        seq_  = 0;')
s=change(s,'        if (!active_ || page_count_ == 0u) return false;','        if (!active_ || !serial_tx_ || page_count_ == 0u) return false;')
s=change(s,'active = active_;','active = active_ && serial_tx_;')
s=change(s,'uint32_t Omap3530AudioPlayer::SampleRateHz() const {','uint32_t Omap3530AudioPlayer::SampleRateHz() const {\n    { std::lock_guard<std::mutex> lk(mtx_); if(nominal_pcm_hz_) return nominal_pcm_hz_; }')
(folder/player.name).write_text(s,encoding='utf-8')
mcbsp=BASE/'cerf/socs/omap3530/omap3530_mcbsp.cpp';s=mcbsp.read_text(encoding='utf-8');inputs.append(mcbsp);s=change(s,'#include "omap3530_sdma.h"','#include "omap3530_sdma.h"\n#include "omap3530_audio_player.h"')
anchor='        if (fire_tx && TxSyncSource() != 0) {'
s=change(s,anchor,'''        if(MmioBase()==0x49022000u && off==kOffSpcr2) {
            const uint32_t regs[]={PeekReg(0x2c),PeekReg(0x28),PeekReg(0x48),PeekReg(0x24),PeekReg(0x20)};
            emu_.Get<Omap3530AudioPlayer>().OnSerialConfig(PeekReg(kOffSpcr2),regs);
        }
'''+anchor)
(folder/mcbsp.name).write_text(s,encoding='utf-8')
for p in [folder/header.name,folder/player.name,folder/mcbsp.name,folder/profile.name]:assert p.is_file()
pins={str(p.relative_to(ROOT)):sha(p) for p in inputs};generated={str(p.relative_to(SOURCE)):sha(p) for p in [folder/header.name,folder/player.name,folder/mcbsp.name,folder/profile.name,SOURCE/'cerf/cerf.vcxproj']}
vswhere=Path('C:/Program Files (x86)/Microsoft Visual Studio/Installer/vswhere.exe');msbuild=subprocess.check_output([str(vswhere),'-latest','-products','*','-requires','Microsoft.Component.MSBuild','-find','MSBuild/**/Bin/MSBuild.exe'],text=True).strip().splitlines()[0];OUT.mkdir(parents=True,exist_ok=True)
args=[msbuild,str(SOURCE/'cerf.sln'),'/m:4','/p:Configuration=Release','/p:Platform=Win32','/p:PlatformToolset=v143','/p:CerfOffline=true','/p:VcpkgEnabled=false','/p:VcpkgEnableManifest=false','/p:VcpkgManifestInstall=false','/p:UseMultiToolTask=true','/p:MultiProcMaxCount=8',f'/p:OutDir={OUT}\\',f'/p:IntDir={OBJ}\\','/verbosity:minimal','/p:CerfExtraDefines=CERF_AZERA_OAT']
with (BUILD/'build-console.txt').open('w') as log:r=subprocess.run(args,stdout=log,stderr=subprocess.STDOUT)
assert not r.returncode,(BUILD/'build-console.txt').read_text(errors='replace')[-6000:]
assert all(sha(ROOT/n)==h for n,h in pins.items()) and all(sha(Path(n))==h for n,h in originals.items())
shutil.copyfile(BASE/'build/Release/Win32/db.json',OUT/'db.json')
report=dict(passed=True,privateHost=str(OUT/'cerf.exe'),privateHostSHA256=sha(OUT/'cerf.exe'),sourceRoot=str(SOURCE),sourceSHA256=pins,generatedSHA256=generated,otherHostSHA256=originals,otherHostsUnchanged=True,originalGuestFirmwareModified=False,syntheticCompletionAdded=False,nominalAzeraClock=44100,physicalClockMeasured=False,scope='Separate emulator: exact original-driver serial profile selects nominal PCM clock, and DMA audio waits for McBSP transmitter enable. Other profiles retain the original TWL clock path. No changes to guest returns, samples or completion deadlines.')
(BUILD/'build-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['sourceSHA256','generatedSHA256','otherHostSHA256']},indent=2))

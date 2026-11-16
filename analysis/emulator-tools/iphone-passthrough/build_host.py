"""Build a separate CERF host whose MUSB peer is a real USB device (TCP bridge).

Copies the private carplay-source tree into phys-source (first run only) and
builds into phys-host. Existing hosts/sources are not modified.
"""
from pathlib import Path
import hashlib, shutil, subprocess, sys
HERE = Path(__file__).resolve().parent; TOOLS = HERE.parent
SOURCE = TOOLS / 'phys-source'; OUT = TOOLS / 'phys-host'; OBJ = TOOLS / 'phys-obj'
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
subprocess.run([sys.executable, str(HERE / 'make_model.py')], check=True)
if not SOURCE.exists():
    subprocess.run(['robocopy', str(TOOLS / 'carplay-source'), str(SOURCE), '/E', '/NFL', '/NDL', '/NJH', '/NJS', '/XD', 'build', '.vs'])
    if (TOOLS / 'carplay-obj').exists() and not OBJ.exists():
        subprocess.run(['robocopy', str(TOOLS / 'carplay-obj'), str(OBJ), '/E', '/NFL', '/NDL', '/NJH', '/NJS'])
target = SOURCE / 'cerf/socs/omap3530'
shutil.copyfile(HERE / 'musb_phys_host.cpp', target / 'omap3530_musb.cpp')
shutil.copyfile(HERE / 'musb_phys_ep0.h', target / 'azera_carplay_musb_ep0.h')
shutil.copyfile(TOOLS / 'carplay-usb/descriptors.h', target / 'descriptors.h')
# Simulated car on the internal UART (vehicle peer, parked-car Micom preview, radio tuner MIM peer),
# taken unchanged from the radio host so G Market sees real-looking source/station data.
for name in ('omap3530_uart.cpp', 'azera_micom_preview.h'):
    shutil.copyfile(TOOLS / 'radio-source/cerf/socs/omap3530' / name, target / name)
# Emulator-only: the CarPlay DMA audio model (44.1k half-buffer timing that matches the
# original driver, plus CERF_AZERA_AUDIO_CAPTURE recording of driver renders and DMA
# reads) from integration-lab/STATUS-carplay-audio-dma.md. OPT-IN (--dma-audio): its SDMA
# model breaks the MUSB bulk DMA the physical iPhone bridge needs (a real phone stalls after
# one 16-byte read), so the default build restores the CarPlay host's original SDMA/McBSP files.
DMA_SOURCE = Path('D:/AzeraEmulators/carplay-audio-dma-source/cerf/socs/omap3530')
DMA_FILES = ('omap3530_audio_player.cpp', 'omap3530_audio_player.h', 'omap3530_mcbsp.cpp', 'omap3530_sdma_base.cpp', 'omap3530_sdma_base.h')
if '--dma-audio' in sys.argv and DMA_SOURCE.exists():
    for name in DMA_FILES: shutil.copyfile(DMA_SOURCE / name, target / name)
    for header in DMA_SOURCE.glob('azera-audio-*.h'): shutil.copyfile(header, target / header.name)
else:
    for name in DMA_FILES: shutil.copyfile(TOOLS / 'carplay-source/cerf/socs/omap3530' / name, target / name)
# Emulator-only: the simulated car also answers the TTS/prompt audio route the
# way the real car was recorded doing (analysis/tests/v8-earcon-evidence.md):
# D0 02 FD 02 -> D0 12 (route granted), D0 02 FD 03 -> D0 13 (released).
micom = (target / 'azera_micom_preview.h').read_text(encoding='utf-8')
anchor = '        } else if(opcode==0x49 && tx[3]==1 && !sound_silent) {'
assert micom.count(anchor) == 1
micom = micom.replace(anchor, '        } else if(opcode==0xFD && tx[3]==2 && (tx[5]==2 || tx[5]==3)) {\n'
                      '            Reply(0xD0,{static_cast<uint8_t>(tx[5]==2 ? 0x12 : 0x13)});\n' + anchor)
# Emulator-only: answer the head unit's source requests (recovered from LibRadio,
# LibCDP, LibAUX, LibUSB, btNeoP) by reporting the new source, as the car's
# controller does: E0 14 <source>. The real car's timing/conditions are not modelled.
anchor = '            if(tx[2]==0xD0) SoundRespond();'
assert micom.count(anchor) == 1
micom = micom.replace(anchor, anchor + '\n'
    '            if(powered && tx[3]>=1 && tx[4]==0x01) {\n'
    '                if(tx[2]==0x8F) Reply(0xE0,{0x14,0x81});\n'
    '                else if(tx[2]==0xA1) Reply(0xE0,{0x14,0xA1});\n'
    '                else if(tx[2]==0xC0) Reply(0xE0,{0x14,0xC0});\n'
    '                else if(tx[2]==0xAD) Reply(0xE0,{0x14,0xAD});\n'
    '                else if(tx[2]==0xC9) Reply(0xE0,{0x14,0xC9});\n'
    '            }')
(target / 'azera_micom_preview.h').write_text(micom, encoding='utf-8')
# Emulator-only: CERF_AZERA_CLOCK_PERMILLE scales the emulated CPU clock so guest
# time can keep up with wall time on this PC (the throttle then holds it at
# real-time speed). Applied to a fresh copy of the shared clock source each build.
clock_src = (TOOLS / 'carplay-source/cerf/jit/guest_cycle_clock.cpp').read_text(encoding='utf-8')
NL = chr(10)
needle = 'GuestCycleClock::Rate GuestCycleClock::Normalized(Rate rate) const {' + NL
scale = r'''    { char* v = nullptr; size_t n = 0; /* AZERA emulator-only clock scale */
      if (!_dupenv_s(&v, &n, "CERF_AZERA_CLOCK_PERMILLE") && v) { const unsigned long pm = strtoul(v, nullptr, 10);
        if (pm >= 100 && pm < 1000 && rate.num > 0) rate.num = rate.num / 1000u * pm; }
      free(v); }
'''
assert clock_src.count(needle) == 1
clock_src = clock_src.replace(needle, needle + scale)
if '#include <cstdlib>' not in clock_src: clock_src = clock_src.replace('#include <algorithm>', '#include <algorithm>' + NL + '#include <cstdlib>')
(SOURCE / 'cerf/jit/guest_cycle_clock.cpp').write_text(clock_src, encoding='utf-8')
# Emulator-only: ARMv6 media instructions (USAT, PKH, UADD8, SEL, UXTAB, USAD8...)
# that the JIT left unimplemented run through a C helper (arm_media_helper.inc), so
# Cortex-A8 builds such as the FFmpeg H.264 decoder run in the emulator.
media_src = (TOOLS / 'carplay-source/cerf/jit/arm/arm_media_space_decoder.cpp').read_text(encoding='utf-8')
assert media_src.count('MarkArmUnimplemented(') == 8, 'arm_media_space_decoder.cpp changed upstream; re-check the media helper patch'
media_src = media_src.replace('MarkArmUnimplemented(', 'MarkArmMediaHelper(').replace('REGISTER_SERVICE(ArmMediaSpaceDecoder);', '#include "arm_media_helper.inc"' + NL + NL + 'REGISTER_SERVICE(ArmMediaSpaceDecoder);')
shutil.copyfile(HERE / 'arm_media_helper.inc', SOURCE / 'cerf/jit/arm/arm_media_helper.inc')
(SOURCE / 'cerf/jit/arm/arm_media_space_decoder.cpp').write_text(media_src, encoding='utf-8')
# Emulator-only diagnostic: CERF_AZERA_ALIGN_LOG=1 logs each guest PC that makes an
# unaligned NEON access (once per PC) and lets the access complete instead of raising
# the alignment fault CE's SCTLR.A would give, so all sites show up in one run.
neon_src = (TOOLS / 'carplay-source/cerf/jit/arm/arm_neon.cpp').read_text(encoding='utf-8')
assert neon_src.count('AlignmentFaults(mmu, base, ') == 4
neon_src = neon_src.replace('AlignmentFaults(mmu, base, ', 'AlignmentFaults(mmu, AZERA_NEON_PC(pc, base), ')
neon_src = neon_src.replace('REGISTER_SERVICE(ArmNeon);', r'''#include <cstdlib>
#include <set>
static thread_local uint32_t g_azera_neon_pc;
#define AZERA_NEON_PC(p, b) (g_azera_neon_pc = (p), (b))
static bool AzeraAlignLog() { static const int on = [] { char* v = nullptr; size_t n = 0; const int r = !_dupenv_s(&v, &n, "CERF_AZERA_ALIGN_LOG") && v && v[0] == '1'; free(v); return r; }(); return on != 0; }

REGISTER_SERVICE(ArmNeon);''')
needle = '    if (required > 1u && (base & (required - 1u)) != 0u) {' + NL
assert neon_src.count(needle) == 1
neon_src = neon_src.replace(needle, needle + r'''        if (AzeraAlignLog()) {
            static std::set<uint32_t> seen;
            if (seen.insert(g_azera_neon_pc).second)
                LOG(Caution, "AZERA-ALIGN pc=%08X va=%08X need=%u ebytes=%u %s\n", g_azera_neon_pc, base, required, ebytes, is_load ? "load" : "store");
            return false;
        }
''')
(SOURCE / 'cerf/jit/arm/arm_neon.cpp').write_text(neon_src, encoding='utf-8')
vswhere = Path('C:/Program Files (x86)/Microsoft Visual Studio/Installer/vswhere.exe')
msbuild = subprocess.check_output([str(vswhere), '-latest', '-products', '*', '-requires', 'Microsoft.Component.MSBuild', '-find', 'MSBuild/**/Bin/MSBuild.exe'], text=True).strip().splitlines()[0]
args = [msbuild, str(SOURCE / 'cerf.sln'), '/m:4', '/p:Configuration=Release', '/p:Platform=Win32', '/p:PlatformToolset=v143', '/p:CerfOffline=true',
        '/p:VcpkgEnabled=false', '/p:VcpkgEnableManifest=false', '/p:VcpkgManifestInstall=false', '/p:UseMultiToolTask=true', '/p:MultiProcMaxCount=8',
        '/p:EnforceProcessCountAcrossBuilds=true', f'/p:OutDir={OUT}\\', f'/p:IntDir={OBJ}\\', '/verbosity:minimal', '/p:CerfExtraDefines=CERF_AZERA_OAT%3BCERF_AZERA_BRIGHTNESS_PEER%3BCERF_AZERA_VEHICLE_PEER%3BCERF_AZERA_RADIO_PEER']
OUT.mkdir(exist_ok=True)
with (OUT / 'build-console.txt').open('w') as console:
    result = subprocess.run(args, stdout=console, stderr=subprocess.STDOUT)
if result.returncode:
    print((OUT / 'build-console.txt').read_text(errors='replace')[-6000:]); raise SystemExit('physical USB host build failed')
shutil.copyfile(TOOLS / 'cerf-source/build/Release/Win32/db.json', OUT / 'db.json')
print('built', OUT / 'cerf.exe', sha(OUT / 'cerf.exe'))

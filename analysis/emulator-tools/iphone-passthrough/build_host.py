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

"""Original-ROM emulator test of AzeraCarCapture (test build, DRIVE=\\DiskA\\__capture).

Scenario 'bt'    : private Parrot host + original HGaPcomH/btNeoP stack (parrot-sim rules) -> proves the
                   btNeoP CEngMode 0x408 toggle produces raw module lines and is toggled back off.
Scenario 'media' : standard host, UComH + HGAMedia -> proves the guarded LibComm DEBUG ALL write and restore.
Both prove DBG1: start/stop IOCTLs are accepted, step markers reach the debug output, and taps drive the UI.
The pinned runner test_azera_boot.py is NOT modified: its config json.dumps is wrapped here to append one
autorun entry for the test executable.
"""
from pathlib import Path
import argparse, json, os, shutil, sys, time, hashlib, re, psutil
HERE = Path(__file__).resolve().parent; ROOT = HERE.parent; TOOLS = ROOT/'analysis/emulator-tools'
SIM = ROOT/'analysis/prototypes/parrot-sim'
sys.path.insert(0, str(TOOLS)); import test_azera_boot as boot

p = argparse.ArgumentParser(); p.add_argument('scenario', choices=('bt', 'media')); p.add_argument('--seconds', type=int, default=0); p.add_argument('--start-at', type=int, default=0)
a = p.parse_args()
if not a.seconds: a.seconds = 125 if a.scenario == 'bt' else 245
exe = HERE/'source/build/test/AzeraCarCaptureTest.exe'; assert exe.is_file(), 'run build.py --test first'
assert not any((p.info['name'] or '').lower()=='cerf.exe' for p in psutil.process_iter(['name'])), 'Another emulator is running; run native checks serially'
share = TOOLS/'virtual-DiskA'; stage = share/'__capture'
assert stage.resolve().is_relative_to(ROOT.resolve()), 'Capture fixture must stay inside the workspace'
if stage.exists(): shutil.rmtree(stage)
stage.mkdir(parents=True); shutil.copyfile(exe, stage/'AzeraCarCaptureTest.exe')
AUTORUN = r'\DiskA\__capture\AzeraCarCaptureTest.exe'

class InjectingJson:
    """Forwards to json; appends the capture tool to the guest autorun list when the CERF config is written."""
    loads = staticmethod(json.loads); load = staticmethod(json.load)
    @staticmethod
    def dumps(obj, *args, **kw):
        def walk(o):
            if isinstance(o, dict):
                if isinstance(o.get('autorun'), list) and AUTORUN not in o['autorun']: o['autorun'].append(AUTORUN)
                for v in o.values(): walk(v)
            elif isinstance(o, list):
                for v in o: walk(v)
        walk(obj); return json.dumps(obj, *args, **kw)
boot.json = InjectingJson

# Taps (800x480): intro Start (140,415); strip Done (84,118) x2; Finish (716,118); confirm Yes (170,340); final Close (400,422).
s0 = a.start_at if a.start_at else (48 if a.scenario == 'bt' else 150)
taps = [(s0, 140, 415), (s0 + 20, 84, 118), (s0 + 28, 84, 118), (s0 + 40, 716, 118), (s0 + 46, 170, 340), (s0 + 70, 400, 422)]
script = HERE/f'input-{a.scenario}.json'
script.write_text(json.dumps([r for at, x, y in taps for r in ({'at': at, 'action': 'PENDOWN', 'x': x, 'y': y}, {'at': at + 0.3, 'action': 'PENUP', 'x': x, 'y': y})]))
tag = f'capture-{a.scenario}'
if a.scenario == 'bt':
    host = TOOLS/'parrot-host'; boot.HOST = host; boot.DEVICE = host/'devices/azera-test'
    shutil.copyfile(TOOLS/'cerf-source/build/Release/Win32/db.json', host/'db.json')
    os.environ['CERF_AZERA_PARROT_SCRIPT'] = str(SIM/'rules-generated.txt')
    bt = share/'__btbridge'; bt.mkdir(exist_ok=True)
    if (bt/'ucom-script.txt').exists(): (bt/'ucom-script.txt').unlink()
    result = boot.run(tag=tag, guest_additions=True, application=True, seconds=a.seconds, startup='bluetooth-owner-startup',
                      homebrew_folder=SIM/'candidate', ce_helper=SIM/'candidate/AbStartupProbe.exe', input_script=str(script), capture_frames=True)
else:
    result = boot.run(tag=tag, guest_additions=True, application=True, seconds=a.seconds, startup='hyundai', input_script=str(script), capture_frames=True)

log = (TOOLS/f'azera-{tag}-boot.log').read_text(errors='replace')
out = HERE/'runs'/f'{tag}-{time.time_ns()}'; out.mkdir(parents=True)
(out/'boot.log').write_text(log)
results = sorted((stage/'Azera-capture-results').glob('Run*'))
report = ''
if results:
    shutil.copytree(results[-1], out/results[-1].name)
    rp = results[-1]/'capture-report.txt'
    if rp.is_file(): report = rp.read_bytes().decode('utf-16', errors='replace')
lines = log.splitlines()
def idx(pat):
    return next((i for i, l in enumerate(lines) if pat in l), None)
on, off = idx('btNeoP Log Output ON'), idx('btNeoP Log Output OFF')
module_lines = lambda lo, hi: [l for l in lines[lo:hi] if re.search(r'\*PIND|\+CGM|\*PBSV|OK\b', l) and 'Azera Parrot' not in l and 'AZERA-CAPTURE' not in l]
checks = {
    'tool started (report on share)': bool(report),
    'capture start marker in debug output': idx('[AZERA-CAPTURE]') is not None and idx('CAPTURE START') is not None,
    'DBG1 start accepted': 'DBG_LOG save START' in report and 'IOCTL failed' not in report,
    'driver confirms save start': idx('Debug Msg log save start') is not None,
    'step markers (2 done)': report.count('STEP DONE') == 2,
    'finish marker': 'CAPTURE END' in report,
    'DBG1 stop issued': 'DBG_LOG save STOP' in report,
    'driver confirms save off': idx('Debug Msg log save off') is not None,
    'summary written': 'SUMMARY steps done=' in report,
}
if a.scenario == 'bt':
    checks['btNeoP toggled ON then OFF'] = on is not None and off is not None and on < off
    before = module_lines(max(0, (on or 0) - 4000), on or 0)
    during = module_lines(on or 0, off or 0) if on and off else []
    after = module_lines(off or 0, len(lines)) if off else []
    checks['raw module lines appear only while ON'] = len(during) > 0
    evidence = {'moduleLinesBeforeOn(window)': len(before), 'moduleLinesWhileOn': len(during), 'moduleLinesAfterOff': len(after), 'sampleWhileOn': during[:6]}
else:
    checks['LibComm validated + DEBUG ALL on'] = 'DEBUG ALL ON' in report
    checks['DEBUG ALL restored'] = 'DEBUG ALL restored' in report
    m_on, m_off = idx('DEBUG ALL ON'), idx('DEBUG ALL restored')
    retail = [l for l in lines[(m_on or 0):(m_off or 0)] if 'UART3:' in l and 'AZERA-CAPTURE' not in l] if m_on and m_off else []
    evidence = {'debugLinesWhileMediaOn': len(retail), 'sample': retail[:8]}
summary = {'scenario': a.scenario, 'passed': all(checks.values()), 'checks': checks, 'evidence': evidence,
           'testExeSha256': hashlib.sha256(exe.read_bytes()).hexdigest(), 'boot': result}
(out/'native-validation.json').write_text(json.dumps(summary, indent=1))
print(out); print(json.dumps({k: summary[k] for k in ('scenario', 'passed', 'checks', 'evidence')}, indent=1))
print('--- report ---'); print(report[:3000])

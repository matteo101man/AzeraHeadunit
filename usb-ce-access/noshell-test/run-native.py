"""Original-ROM test of CE desktop helper v2 in the car's normal-boot condition (no CE shell).

The car never starts explorer.exe in normal mode (HKLM\\Init Launch50 is empty), while the CERF
fixture does. AzeraNoShellProbe.exe (emulator-only) terminates explorer.exe after the Hyundai
programs start. Then: factory RADIO key, tap the Homebrew header "CE Desktop" button, tap
"Return to Hyundai". The helper must start explorer.exe itself, reveal the desktop, and
restore the same Hyundai window with the shell hidden again.
The pinned runner test_azera_boot.py is NOT modified: its config json.dumps is wrapped.
"""
from pathlib import Path
import json, shutil, sys, time, hashlib, re
HERE = Path(__file__).resolve().parent; ROOT = HERE.parents[1]; TOOLS = ROOT / 'analysis/emulator-tools'
sys.path.insert(0, str(TOOLS)); import test_azera_boot as boot
helper = ROOT / 'usb-ce-access/AzeraCEAccess-v2/AzeraDesktop.exe'
probe = HERE / 'build/out/AzeraNoShellProbe.exe'
assert helper.is_file() and probe.is_file()
share = TOOLS / 'virtual-DiskA'; stage = share / '__noshell'
if stage.exists(): shutil.rmtree(stage)
stage.mkdir(parents=True); shutil.copyfile(probe, stage / 'AzeraNoShellProbe.exe')
AUTORUN = '\\DiskA\\__noshell\\AzeraNoShellProbe.exe'

class InjectingJson:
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

# 800x480: CE Desktop header button (476,36); Return to Hyundai card centre (400,403).
script = HERE / 'input.json'
rows = [{'at': 65, 'action': 'RADIO'}]
for at, x, y in ((105, 476, 36), (160, 400, 403)):
    rows += [{'at': at, 'action': 'PENDOWN', 'x': x, 'y': y}, {'at': at + 0.3, 'action': 'PENUP', 'x': x, 'y': y}]
script.write_text(json.dumps(rows))
tag = 'ce-noshell'
result = boot.run(tag=tag, guest_additions=True, application=True, seconds=200, startup='controller-plugin',
                  readonly_maps=True, micom_preview=True, homebrew_folder=ROOT / 'usb-sky-menu/AzeraSkyMenu-v10',
                  ce_helper=helper, input_script=str(script), capture_frames=True)
log = (TOOLS / f'azera-{tag}-boot.log').read_text(errors='replace')
out = HERE / 'runs' / f'{tag}-{time.time_ns()}'; out.mkdir(parents=True)
(out / 'boot.log').write_text(log)
lines = log.splitlines()
def at(pattern):
    return next((i for i, l in enumerate(lines) if pattern in l), None)
order = ['NOSHELL: DesktopExplorerWindow absent', 'PHASE no CE shell running', 'PHASE CE shell started by helper',
         'Existing CE desktop revealed', 'Hyundai window restored', 'Helper ended']
positions = {p: at(p) for p in order}
checks = {
    'car-like start: no CE shell before the button': positions[order[0]] is not None and at('NOSHELL: HHTaskBar absent') is not None,
    'helper started explorer.exe itself': positions[order[1]] is not None and positions[order[2]] is not None,
    'desktop revealed, Hyundai frame hidden': positions[order[3]] is not None,
    'Return restored the same Hyundai window': positions[order[4]] is not None and positions[order[5]] is not None,
    'phases in order': all(positions[a] is not None and positions[b] is not None and positions[a] < positions[b] for a, b in zip(order, order[1:])),
    'no refusal logged': at('Desktop transition refused') is None,
}
summary = {'passed': all(checks.values()), 'checks': checks, 'helperSha256': hashlib.sha256(helper.read_bytes()).hexdigest(),
           'phaseEvidence': [lines[p] for p in positions.values() if p is not None], 'frames': result.get('capturedFrames'),
           'physicalCarTested': False, 'boot': result}
(out / 'native-validation.json').write_text(json.dumps(summary, indent=1))
(HERE.parent / 'noshell-native-validation.json').write_text(json.dumps({k: summary[k] for k in ('passed', 'checks', 'helperSha256', 'phaseEvidence', 'frames', 'physicalCarTested')}, indent=1))
print(out); print(json.dumps({k: summary[k] for k in ('passed', 'checks', 'phaseEvidence')}, indent=1))

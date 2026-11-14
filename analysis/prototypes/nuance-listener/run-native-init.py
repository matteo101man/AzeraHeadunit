"""Run the isolated initialization helper in disposable CE emulator storage.

No physical car/USB access; no microphone, speaker, recognition or OEM IPC.
Stop the workbench preview before running this script.
"""
from pathlib import Path
import argparse
import hashlib
import json
import shutil
import re
import sys
import psutil
from contextlib import nullcontext
from asr_resources import mounted_headers

ROOT = Path(__file__).resolve().parents[3]
HERE = Path(__file__).resolve().parent
TOOLS = ROOT / 'analysis/emulator-tools'
HOST = TOOLS / 'cerf-source/build/Release/Win32/cerf.exe'

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--seconds', type=int, default=150)
    parser.add_argument('--tag', default='nuance-private-init-long')
    parser.add_argument('--asr-backup', type=Path,
                        help='Collected Run folder containing the factory ASR_DB tree; exposed read-only')
    args = parser.parse_args()
    if not 30 <= args.seconds <= 180:
        raise ValueError('Native test must remain bounded to 30–180 wall seconds')
    if not args.tag.replace('-', '').replace('_', '').isalnum():
        raise ValueError('Use a simple alphanumeric test tag')
    for process in psutil.process_iter(['name', 'exe']):
        if (process.info['name'] or '').lower() == 'cerf.exe':
            if process.info['exe'] and Path(process.info['exe']).resolve() == HOST.resolve():
                raise RuntimeError('Stop the current native preview before this test')
    staging = HERE / 'native-staging'
    staging.mkdir(exist_ok=True)
    helper = HERE / 'build-output/NuanceInitProbe.exe'
    helper_sha = hashlib.sha256(helper.read_bytes()).hexdigest()
    shutil.copyfile(helper, staging / 'AzeraSkyMenu.exe')
    sys.path.insert(0, str(TOOLS))
    import test_azera_boot
    stage_log = TOOLS / 'virtual-DiskA/__homebrew_test/NuanceInitProbe.txt'
    if stage_log.exists():
        stage_log.unlink()
    if args.asr_backup and not (TOOLS/'virtual-DiskA').exists():
        shutil.copytree(ROOT/'My Device/DiskA', TOOLS/'virtual-DiskA')
    resources = mounted_headers(ROOT/'My Device/DiskA', TOOLS/'virtual-DiskA', args.asr_backup) if args.asr_backup else nullcontext(None)
    with resources as resource_report:
        report = test_azera_boot.run(
            tag=args.tag, guest_additions=True, application=True,
            seconds=args.seconds, startup='homebrew', homebrew_folder=staging,
            stop_on_private_exception=True,
            private_completion_marker=(stage_log, 'main_complete=00000001'),
            readonly_asr_root=args.asr_backup)
    report['asr_resources'] = resource_report
    report['helper_sha256'] = helper_sha
    report['listener_sha256'] = hashlib.sha256((TOOLS/'virtual-DiskA/__homebrew_test/AzeraVoice.exe').read_bytes()).hexdigest()
    report['recognition_tested'] = True
    report['microphone_tested'] = False
    boot_log = TOOLS / f'azera-{args.tag}-boot.log'
    if not boot_log.exists():
        boot_log = HOST.parent / 'azera-boot.log'
    lines = boot_log.read_text(errors='replace').splitlines() if boot_log.exists() else []
    report['private_process_exceptions'] = [
        dict(exception=line, detail=lines[index+1] if index+1 < len(lines) else '')
        for index, line in enumerate(lines)
        if "Exception '" in line and ("'AzeraSkyMenu.exe'" in line or "'AzeraVoice.exe'" in line)]
    private_pids = {match.group(1) for line in lines
                    if (match := re.search(r'Azera guest process pid=([0-9A-Fa-f]+) name=AzeraSkyMenu\.exe', line))}
    report['private_application_error_dialog'] = any(
        'Azera guest window' in line and 'title=Application Error' in line and
        any(f'pid={pid} ' in line for pid in private_pids) for line in lines)
    if stage_log.exists():
        shutil.copyfile(stage_log, HERE / f'{args.tag}-stage-log.txt')
        shutil.copyfile(stage_log, HERE / 'native-init-stage-log.txt')
        report['stage_log'] = stage_log.read_text(encoding='utf-16')
        print(report['stage_log'])
    else:
        report['stage_log'] = None
        print('No native stage log produced.')
    status_lines = [line for line in (report['stage_log'] or '').splitlines()
                    if line.startswith('NuanceInitProbe stage=')]
    report['initialization_verified'] = bool(
        any(re.search(r'NuanceInitProbe stage=00000009 status=00000000[^\r\n]*ready=(?:00000001|1)(?=\s|$)', line) for line in status_lines) and
        not report['private_process_exceptions'] and not report['private_application_error_dialog'])
    report['dialog_completed'] = bool(
        status_lines and
        re.search(r'NuanceInitProbe stage=0000000F status=00000000', status_lines[-1]) and
        'main_complete=00000001' in status_lines[-1] and
        not report['private_process_exceptions'] and
        not report['private_application_error_dialog'])
    result_lines=[line.strip() for line in (report['stage_log'] or '').splitlines()
                  if line.strip() and not line.startswith('NuanceInitProbe')]
    report['semantic_choice']=next((line for line in result_lines if line.startswith('>')), None)
    report['exact_wake_verified']=bool(report['dialog_completed'] and
        report['semantic_choice']=='>s.line_userselection<' and
        sum(line in ('hey jarvis','HEY JARVIS') for line in result_lines)==1)
    fixture_text=report['stage_log'] or ''
    report['live_wake_command_clean_shutdown_verified']=bool(
        'VoiceLiveFixture wakes=1 commands=1 command_id=1 dropped=0 state=6 error=0 main_complete=00000001' in fixture_text and
        not report['private_process_exceptions'] and not report['private_application_error_dialog'])
    report['pause_resume_verified']=bool(report['live_wake_command_clean_shutdown_verified'] and
        'pause_verified=1 resume_verified=1' in fixture_text)
    if report['live_wake_command_clean_shutdown_verified']:
        report['initialization_verified']=any('NuanceInitProbe stage=00000009 status=00000000' in line for line in lines)
        report['dialog_completed']=True
        recognized=[line.split('UART3: ',1)[1].strip() for line in lines if 'UART3: ' in line]
        report['exact_wake_verified']=recognized.count('hey jarvis')==1
        report['unarmed_command_ignored_verified']=recognized.count('stop music')==2 and recognized.index('stop music')<recognized.index('hey jarvis')
    (HERE / f'{args.tag}-report.json').write_text(json.dumps(report, indent=2) + '\n')

if __name__ == '__main__':
    main()

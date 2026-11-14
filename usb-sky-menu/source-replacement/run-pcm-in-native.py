"""Run the maintained microphone owner against the original CE wave driver."""
from pathlib import Path
import hashlib, json, re, shutil, sys, time
import native_host

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
OUT = HERE.parent / 'GMarket-replacement-v1-candidate'
def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

producer = digest(Path(__file__))
synthetic_input = '--synthetic-input' in sys.argv[1:]
if synthetic_input:
    sys.argv.remove('--synthetic-input')
prefix = 'pcm-in-fixture-native' if synthetic_input else 'pcm-in-native'
report_file = OUT / (prefix + '-validation.json')
console_file = OUT / (prefix + '-console.txt')
archive = OUT / (prefix + '-runs') / str(time.time_ns())
archive.mkdir(parents=True, exist_ok=True)
for path in (report_file, console_file):
    if path.exists():
        shutil.copyfile(path, archive / path.name)
binary = OUT / 'GMarketPcmInTest.exe'
expected = digest(binary)
build = json.loads((OUT / 'pcm-in-test-build-validation.json').read_text())
assert build['sha256'] == expected
source_hashes = build['sourceFilesSHA256']
assert all(digest(HERE / name) == value for name, value in source_hashes.items())
sys.path.insert(0, str(ROOT / 'analysis/emulator-tools'))
import test_azera_boot as boot
host_evidence = native_host.prepare(boot, 'pcm-in-native-host')
host_binary = boot.HOST / 'cerf.exe'
host_hash = digest(host_binary)
host_sources = {str(path.relative_to(ROOT)).replace('\\', '/'): digest(path) for path in
    [ROOT / 'analysis/emulator-tools/test_azera_boot.py'] + list(
    (ROOT / 'analysis/emulator-tools/cerf-source/cerf/socs/omap3530').glob('omap3530_sdma*'))}
SHARE = ROOT / 'analysis/prototypes/usb-startup/gmarket-pcm-in-test/share'
SHARE.mkdir(parents=True, exist_ok=True)
shutil.copyfile(binary, SHARE / 'AzeraUsbStartupProbe.exe')
(SHARE / 'GM-PCM-IN-EMULATOR-ONLY.marker').write_text(
    'Synthetic microphone permission. Emulator only. Never deploy to the headunit.\n')
result_file = SHARE / 'pcm-in-result.txt'
if result_file.exists():
    result_file.rename(SHARE / f'pcm-in-result.previous-{time.time_ns()}.txt')
tag = 'gmarket-pcm-in-fixture' if synthetic_input else 'gmarket-pcm-in-worker'
result = boot.run(tag=tag, guest_additions=True,
    application=False, seconds=100, micom_preview=False,
    usb_startup_test_root=SHARE, usb_startup_positive_control=True,
    private_completion_marker=(result_file, 'input native wave'), extra_logs=('PERIPH',),
    microphone_fixture=synthetic_input)
console = ROOT / ('analysis/emulator-tools/azera-' + tag + '-boot.log')
text = console.read_text(errors='replace')
exceptions = [line for line in text.splitlines()
    if "Exception '" in line and "'AzeraUsbStartupProbe.exe'" in line]
outcome = result_file.read_text(encoding='utf-16') if result_file.exists() else 'NO COMPLETION'
match = re.fullmatch(r'PASS input native wave T107 S0 F24 N([0-9]+) R3 E0 A0 P0 D0 C0 X0', outcome)
completion = bool(match and 0 < int(match[1]) <= 26400)
timeout_cleanup = bool(re.fullmatch(
    r'FAIL input native wave T3 S6 F0 N0 R0 E0 A1460 P0 D6 C1460 X0', outcome))
stable = (digest(Path(__file__)) == producer and digest(binary) == expected
    and digest(SHARE / 'AzeraUsbStartupProbe.exe') == expected
    and digest(host_binary) == host_hash
    and all(digest(ROOT / name) == value for name, value in host_sources.items())
    and all(digest(HERE / name) == value for name, value in source_hashes.items()))
passed = (completion and stable and result.get('stoppedOnPrivateCompletion', False)
    and not result['fatalReported'] and not exceptions)
fixture_delivery = ('[Azera-Microphone-Fixture] SYNTHETIC zero ADC input enabled;' in text
    and '[Azera-Microphone-Fixture] delivered zero ADC half' in text)
passed = passed and result['syntheticMicrophoneFixture'] == synthetic_input
passed = passed and (fixture_delivery if synthetic_input else not fixture_delivery)
report = {'passed': passed, 'outcome': outcome, 'nativeHost': host_evidence,
    'scope': 'Original CE ROM wave input open/start/completion, exact frame leases, return/requeue, reset/unprepare/close across three rounds with synthetic permission; no physical microphone or recognition proof',
    'physicalHardwareTested': False, 'syntheticMicrophonePermission': True,
    'syntheticADCInput': synthetic_input, 'emulatorSHA256': host_hash,
    'syntheticADCTraceEvidence': fixture_delivery,
    'emulatorSourceFilesSHA256': host_sources,
    'nativeWaveDriverTested': passed, 'frameCompletionEvidence': completion,
    'nativeOpenStartTimeoutCleanupEvidence': timeout_cleanup and stable
        and result.get('stoppedOnPrivateCompletion', False)
        and not result['fatalReported'] and not exceptions,
    'speechEngineInitialized': False, 'controllerIntegrated': False,
    'fullArbitrationTested': False, 'sampleDataStored': False,
    'stableBytesVerified': stable, 'sourceFilesSHA256': source_hashes,
    'producerSHA256': producer, 'probeSHA256': expected,
    'privateExceptions': exceptions, 'boot': result}
shutil.copyfile(console, console_file)
report_file.write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps({key: report[key] for key in
    ('passed', 'outcome', 'scope', 'physicalHardwareTested')}, indent=2))
if not passed:
    raise SystemExit(1)

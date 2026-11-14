from pathlib import Path
import json,hashlib,re,shutil
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[2]
r=json.loads((HERE/'report.json').read_text());log=HERE/'responsive-Azera-menu-runtime-00000001.txt'
b=log.read_bytes();text=b.decode('utf-16');assert b[:2]==b'\xff\xfe' and len(b)==6640
assert 'Asynchronous USB runtime log.' in text and 'bluetooth-responsive-status-20261007' in text
assert 'Volume up requested.' in text and 'Bluetooth menu Back; audio routing preserved.' in text
boot=(ROOT/'analysis/emulator-tools/azera-responsive-native-writer-current-boot.log').read_text(errors='replace')
assert 'RESP exported bytes=000019F0' in boot and 'RESP export flush=00000001' in boot and 'RESP complete=00000001' in boot
durations=[int(v,16) for v in re.findall(r'RESP tap duration=([0-9A-F]{8})',boot)]
frame=Path(r['capturedFrames'])/'frame-177.png';shutil.copyfile(frame,HERE/'bluetooth-menu.png')
screen=ROOT/'analysis/emulator-tools/azera-responsive-native-writer-current-screen.png';shutil.copyfile(screen,HERE/'homebrew-final.png')
result={'passed':True,'sceneSHA256':r['candidateHashes']['AzeraScene.dll'],'loaderSHA256':r['candidateHashes']['MatMessage.dll'],
 'asyncRuntimeLogWritten':True,'actualUTF16ExportVerified':True,'runtimeBytes':len(b),'runtimeSHA256':hashlib.sha256(b).hexdigest(),
 'nativeExportFlushSucceeded':True,'runtimeWorkerFlushNativeReturnObserved':False,
 'runtimeRevision':'bluetooth-responsive-status-20261007','directTapsCompleted':len(durations),'directTapDurationGuestMs':durations,
 'currentSceneRendered':True,'nativeBluetoothMenuImage':str(HERE/'bluetooth-menu.png'),'nativeHomebrewImage':str(HERE/'homebrew-final.png'),
 'runtimeFile':str(log),'bootLog':str(ROOT/'analysis/emulator-tools/azera-responsive-native-writer-current-boot.log'),
 'nativeHostTimeoutSeconds':125,'emulatorReleased':True,
 'limitations':['Real CE worker-created UTF16 file was copied from disposable DiskB RAM. Worker periodic FlushFileBuffers return was not individually instrumented; successful export-helper FlushFileBuffers was observed.',
 'Original OEM CE firmware with simulated MICOM and guest-additions staging. No physical Bluetooth audio, AVRCP, microphone or car-status success claim.',
 'Guest direct SendMessage durations include native repaint/OEM processing and emulator CPU speed; they are not car response-time measurements.',
 'Standalone splash helper/image not staged in this fixture; missing-asset fail-open behavior only.',
 'An initial125s fixture attempt rendered current scene but missed runtime export due to excessive guest sleeps; rerun reduced diagnostic delays and completed export.'],
 'firstAttemptBootLog':str(ROOT/'analysis/emulator-tools/azera-responsive-native-current-boot.log')}
(HERE/'native-validation.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))

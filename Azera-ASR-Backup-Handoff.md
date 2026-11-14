# Missing factory speech resource

Latest October 7 update supersedes the collection/removal assumptions below: v2's real car report now confirms the required font exists and should be 61,348,187 bytes, but only 9,306,112 bytes were saved. The user hit Stop after the UI became unresponsive. This stopped run is preserved with hashes at `analysis/device-results/asr-backup-stopped-20261007/Run00000001`; it is not a complete voice font or proof of source corruption. The initializer now refuses a nonempty font when its collector report says it was not completely copied. ASR v3 is available locally with a worker copy thread and a separate UI message loop; 28 ARM interleaving/error cases and native CE thread startup/join on the missing-ASR path passed. Use v3 for the next collection, after resolving USB write reliability and prioritizing splash diagnostics.

The owner has clarified that v7 uninstall was assumed after selecting No in the installer; it is not verified, and the splash still occurs. No v10 or CE helper was installed. See `Azera-Splash-Recovery-Handoff.md` for the diagnostic tool that checks actual plugin presence and offers exact known-plugin backup/quarantine. A second Yes was required in the v7 uninstall confirmation.

October 7 physical update: v1 was busy on a DAT file and was interrupted before completion. Its seven-file run is preserved at `analysis/device-results/asr-backup-interrupted-20261007/Run00000001`. The required voice font is 0 bytes; report.txt contains only the BOM. This is an incomplete copy, not evidence that the source font is empty. Native initialization remains blocked. The resource validator now refuses an empty font.

Use the separately staged `E:\AzeraASRBackup-v2\AzeraASRBackup.exe` for the next collection. It displays byte progress about once per second, flushes the report before the first read and during progress, and preserves all old runs. It passed 26 compiled ARM fixture cases and all imports resolve in recovered COREDLL; physical v2 operation is untested. A blocked synchronous storage call can still stall the UI/Stop control. Return the entire run folder after the completion dialog.

The owner confirms the FM/AM startup-button method reached CE and v7 was removed. Normal OEM display and reversing camera still need verification after restart before further menu installations.

Native private initialization opens the acoustic model, starts the TTS library, enumerates and opens the voice, and then fails while applying voice parameters. The traced failure is an actual `fopen` returning NULL for:

`\DiskA2\ASR_DB\RealSpeakSolov4\speech\components\ps_vf_samanthaslow_dri40s_vssq5_f22.dat`

The original factory `.hdr` names that exact file. It is absent from the supplied project dump and the connected USB's filenames. Physical-car presence has not been checked. The smaller DiskA `apdb` and `ps_us` files open successfully. This does not establish a failure on the physical car.

## Collect the missing folder

1. Put the separate `AzeraASRBackup-v1` folder on USB. This helper runs directly; there is no installer.
2. Open the headunit's Windows CE desktop and browse to USB (`DiskB`).
3. Open `AzeraASRBackup-v1` and run `AzeraASRBackup.exe`.
4. Wait for the result message. The helper shows progress and has a Stop button. Keep partial output if it reports an error.
5. Back on the computer, copy the `Azera-ASR-backup` folder from beside the executable into this project, including its new `Run00000001` folder. Later runs use fresh numbered folders.

Keep `report.txt` together with `ASR_DB`. The report says whether the required voice font was copied, and records missing source folders, read/write failures, counts, and byte totals.

The helper reads only `\DiskA2\ASR_DB`. It creates new USB output and does not install, delete, overwrite old backups, change registry settings, or contact OEM processes.

## Resume verification

After obtaining the backup, expose its ASR_DB files read-only to the disposable emulator and rerun actual PAK, both PPLs, CNC, slot commit, and dialog initialization. Completion requires native stage 9 / status 0 / ready 1, successful cleanup and worker completion, and no private-process exception. Passing mock fixtures alone does not establish readiness. Listening, microphone operation, and successful wake recognition remain separate unverified work.

The prepared runner accepts `--asr-backup` pointing at the collected Run folder. It temporarily maps only disposable `.hdr` references to the existing host-enforced read-only alias and restores those headers after the test. It refuses a missing required voice font. Original firmware headers and the collected data are not edited.

Native evidence: `analysis/prototypes/nuance-wake/native-missing-voicefont-diagnosis.json` and `analysis/emulator-tools/azera-nuance-private-resource-paths-boot.log`.

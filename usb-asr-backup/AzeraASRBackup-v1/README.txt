Azera ASR resource backup v1

1. Extract this AzeraASRBackup-v1 folder to the USB root.
2. Open the Windows CE desktop and Explorer using your existing method or CE Desktop button.
3. Run \DiskB\AzeraASRBackup-v1\AzeraASRBackup.exe.
4. Wait for the completion dialog. Stop backup cancels and keeps partial output.
5. Return the entire new Azera-ASR-backup\Run00000001 folder (or next numbered run), including report.txt and ASR_DB.

Output is beside the executable, normally:
\DiskB\AzeraASRBackup-v1\Azera-ASR-backup\Run00000001\

This helper copies only \DiskA2\ASR_DB and its descendants. It explicitly reports whether this exact required voice-font file exists and was copied:
\DiskA2\ASR_DB\RealSpeakSolov4\speech\components\ps_vf_samanthaslow_dri40s_vssq5_f22.dat

The original voice-font request currently blocks the private recognizer initializer because that file is absent from the supplied desktop backup. This helper will determine whether the physical headunit has it. It does not run speech recognition or access the microphone/speaker.

Every run uses a fresh numbered directory; existing backups/files are never overwritten. Source files are read-only. No files are deleted, no app is installed, and no registry, OEM IPC, serial port, map data outside ASR_DB, firmware or model changes are made. Do not rename it install.exe or run a Hyundai updater.

report.txt is UTF-16 with a BOM. It includes source/required-file attributes, copied paths, errors, counts and bytes. Numbers are hexadecimal. Byte totals use high:low 32-bit words, for example 0x00000000:0x00100000 means 1 MiB. Copied-byte totals include only complete, expected-size files with successful write/flush/close; written-byte totals also include partial files. Keep incomplete files and logs when an error occurs.

Paths are limited to 259 characters, directory depth to 20 and total entries to 100000. Dot/dot-dot entries are skipped; special/reparse entries are refused. USB setup failure stops before copying source files. Missing source or required font is reported clearly. Large resources are copied in 64 KiB chunks with a responsive Stop control.

Validation: 25 actual ARM PE filesystem/cancellation/error cases passed, including a relocated image and Unicode paths. All imported APIs resolve in the original recovered COREDLL. Physical-car execution is not yet verified. This USB helper requires no installer.

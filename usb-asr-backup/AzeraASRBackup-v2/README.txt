Azera ASR backup v2 — diagnostic retry

First restart the headunit after removing v7 and verify the normal display and reversing camera. Do not reinstall the menu yet.

Run \DiskB\AzeraASRBackup-v2\AzeraASRBackup.exe from the CE desktop.
The window shows the current filename and decimal bytes copied / expected file bytes. It refreshes about once per second of active copying, rather than repainting the long path on every chunk. Large DAT files may take time; increasing byte counts mean the copy is progressing.

Wait for the finished-results dialog. Return the entire new Azera-ASR-backup\RunNNNNNNNN folder, including report.txt. Each run is fresh; existing results are preserved. A partial file is not usable as a voice font.

The UTF-16 report saves source status, COPY START and FIRST READ checkpoints before copying, then progress during copying and each completed file. Progress records are hexadecimal byte counts (high:low). The checkpoints describe the last completed progress; they do not prove exactly which driver call stalled. The collector rejects an empty required font.

Stop backup is checked between chunks. A synchronous headunit storage read/write/flush that blocks can still freeze the window and delay Stop. This update improves progress visibility and preserves diagnostic logs; it does not fix a blocked storage driver. Do not remove the USB during copying. After the completion dialog, exit CE and power down normally before removing it.

Source reads are limited to \DiskA2\ASR_DB. Output goes only into a fresh folder beside this executable. No installer, source modification, deletion, firmware flashing, registry changes, microphone capture or speech recognition occurs. The v1 helper and its incomplete results are preserved separately.

Validation: 26 compiled ARM PE filesystem/error/cancellation cases, including relocated execution, visible byte progress, durable pre-read checkpoints and empty required-font refusal. This v2 build has not been tested in the physical car.

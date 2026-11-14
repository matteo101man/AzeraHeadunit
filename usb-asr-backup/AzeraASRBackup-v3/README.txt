Azera ASR backup v3 — threaded collector

Prioritize the splash diagnostic before another long ASR collection. From CE, run:
\DiskB\AzeraASRBackup-v3\AzeraASRBackup.exe

Wait for the completion dialog. Return the entire new Azera-ASR-backup\RunNNNNNNNN folder beside this executable, including report.txt and ASR_DB. Do not use the previous partial voice-font file as a recognizer resource.

The required voice font in the latest car report is 61,348,187 bytes (about 58.5 MiB). The previous run was stopped after 9,306,112 bytes. That is not a complete font and the stopped report does not establish source corruption.

File copying now runs on a worker thread; the UI has its own message loop. The window shows copied/expected bytes and whether the worker is reading the source, writing USB, or flushing USB, with seconds spent in that operation. Increasing bytes indicate progress; a large file can take time.

Stop backup requests cancellation between chunks. The window should remain responsive during a slow synchronous storage call, but Stop cannot cancel a driver call already blocked. It will say Stop requested; waiting for storage call until that call returns. Do not pull the USB while copying or waiting for storage cleanup. The completion dialog appears only after the worker joins and file handles close.

Every run is fresh. Source reads remain restricted to DiskA2\ASR_DB; writes are confined to fresh USB output. There is no installer, deletion, firmware/registry change, microphone capture or recognizer execution. The copy and diagnostic checkpoints remain in UTF-16 report.txt. Empty or wrong-size required fonts do not count as successful copies.

Validation: 28 compiled ARM cases with separate UI/worker stacks and a suspended source-read/UI cancellation interleaving; native original CE thread creation/critical sections/join passed on the missing-ASR path. This does not validate physical storage-driver latency or the complete factory data copy. Physical v3 operation is untested.

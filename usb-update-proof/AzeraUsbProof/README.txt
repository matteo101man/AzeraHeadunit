AZERA REVERSIBLE USB APPLICATION INSTALL PROOF v1

Purpose: prove that a homebrew ARM application can be installed from USB,
survive a normal restart on DiskA3, and be removed again.
This is NOT an OS firmware flash, OEM update-screen test, or recovery test.
The installer has passed ARM emulator tests; this version is not device-tested.

1. Extract the ZIP and copy its AzeraUsbProof folder to the USB root.
   Leave the executable named AzeraUsbProof.exe. Do not rename it install.exe.
2. Enter the Windows CE desktop using your existing method.
3. Open \DiskB\AzeraUsbProof\AzeraUsbProof.exe.
4. Choose YES to install. It creates ONLY:
   \DiskA3\AzeraHomebrewProof\Proof.exe
   An existing target folder causes refusal; no files are overwritten.
5. You may launch the installed proof immediately. Close its message box.
6. Restart the head unit normally. Return to the CE desktop and open:
   \DiskA3\AzeraHomebrewProof\Proof.exe
   Seeing the proof message from this internal path AFTER the restart is the
   persistence test. Launching the USB installer alone does not prove this.
7. Close the proof. Run the USB installer again, choose NO for uninstall,
   then YES to confirm removal. It deletes only the byte-identical Proof.exe
   and removes the dedicated folder only if empty. Modified files are refused;
   extra files are preserved. Cancel exits without an internal change.
8. Copy every Azera-proof-log-XXXXXXXX.txt from the USB root back here.
   Tell Codex whether the internal proof opened after the restart, whether
   removal succeeded, and any dialog/error you saw.

Writes are restricted to that new proof folder and fresh USB log files.
There is no DiskA2 map-drive access, raw disk I/O, partition change, registry
change, startup change, factory-mode command, or OEM binary replacement.
The embedded proof itself only displays a message and exits.

Errors:
- If DiskA3 is unavailable or read-only, the installer reports failure and
  does not change protection settings or switch to another internal drive.
- A failed write/flush/read-back check attempts to remove only the file and
  fresh folder created by that attempt. Cleanup can fail on real storage;
  keep the log and report the dialog instead of deleting unrelated files.
- If the proof is running, close it before uninstalling.
- If the file differs, uninstall refuses it. Retain it for diagnosis.
- A USB log failure is reported. Keep partial logs.

An OS update package still requires separate validation of the image format,
write path and recovery behavior. Do not feed the recovered raw OS image to
the factory flasher on the basis of this test.

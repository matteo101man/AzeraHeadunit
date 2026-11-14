# USB installer retry v7.1

User reported a clipped USB-log failure before v7 installed. USB E: was accessible on this computer; only `Azera-sky-install-00000001.txt` existed, containing the old v3 uninstall result. No new v7 log existed. User can create a DiskB folder in CE. The original v7 installer on USB matches SHA256 `9153d96a17a95fbd253632fc0356b859a7ea29c71824ea39517b76017ed96292`.

The actual device error is not established. Avoid claiming flush unsupported or that the collision is conclusively responsible. The old installer depended on error 80/183 after CREATE_NEW collided with an existing log. The repaired installer skips existing files before creation, handles a concurrent collision with a second attributes check, and tries the directory containing its EXE if root log creation fails. File creation still uses CREATE_NEW and never overwrites old logs. Write or flush failures still stop before installing. Error dialog now gives stage and captured hexadecimal error on short separate lines.

Only the installer changed. DLL, standalone scene and Wi-Fi helper remain byte-for-byte v7. New installer SHA256 `0156301ff45c20f1c929d7e678822a3cd6489dbb607529d395aa897e5e6e99bb`. Original package is preserved. `usb-sky-menu/AzeraSkyMenu-v7.1-USB.zip` maps the staging folder back to `AzeraSkyMenu-v7` for the unchanged Wi-Fi helper path.

A separate fixed executable was copied and hash-verified on the attached USB at `E:\AzeraSkyMenu-v7\AzeraMenuInstall-USBfix.exe`; original executable and old log retained. User should run this distinct file from the existing CE desktop method. If it fails, obtain Stage and Error from the short dialog. No physical installation was performed here.

30 ARM installer cases passed, including existing log with nonstandard collision error, root denied/folder fallback, create/write/short-write/flush diagnostics and the prior exact-payload install/uninstall, cleanup and confinement checks. Evidence: `usb-sky-menu/v7.1-installer-emulation-validation.json`.

User explicitly authorized replacing the original USB installer. E:\AzeraSkyMenu-v7\AzeraMenuInstall.exe now contains the fixed installer, SHA256 0156301ff45c20f1c929d7e678822a3cd6489dbb607529d395aa897e5e6e99bb, hash verified after copying. Original workspace v7 package remains preserved. User may run the standard filename.


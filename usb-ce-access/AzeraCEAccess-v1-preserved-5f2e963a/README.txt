Azera CE Desktop Access v1

Install separately from Homebrew:
1. Extract AzeraCEAccess-v1 to the USB root.
2. From CE Explorer, run \DiskB\AzeraCEAccess-v1\AzeraCEAccessInstall.exe.
3. YES installs only \DiskA3\CeAccess\AzeraDesktop.exe with complete byte-for-byte read-back.
4. In Homebrew v10 or later, use the CE Desktop header button on Radio, Sound or Clock Setting.
5. Return to Hyundai restores the same running OEM root window. Closing this helper also requests restore.

The CE Desktop button is supplied by the separate Homebrew v10 package. Installing this helper alone does not add a button or alter the Homebrew MatMessage.dll. Existing DiskA3\Isv files are allowed and left untouched.

NO in this same installer removes only its exact matching AzeraDesktop.exe. It refuses changed files and retains a folder containing other files. Keep this installer for removal. Cancel changes nothing.

The helper requires an already running CE shell and a verified Hyundai window. It temporarily hides that OEM root, reveals DesktopExplorerWindow/HHTaskBar, and keeps Return to Hyundai above the taskbar. It does not terminate OEM processes, create another Explorer, change registry/startup, or patch firmware. OEM physical keys may bring Hyundai back into view; the helper does not fight them. Replaced/invalid owner windows are not restored through stale handles.

Optional fresh USB reports: Azera-ce-access-runtime-XXXXXXXX.txt (helper) and Azera-ce-access-install-XXXXXXXX.txt (installer). Existing files are never overwritten. Helper desktop access still works if USB logging is unavailable.

ARM callback/window fixtures and installer fault tests passed. Native original CE integration passed on the emulated Radio screen: CE Desktop revealed the actual shell and Return restored the same Radio window. Physical-car operation has not yet been verified. Desktop access by the previous OEM sequence remains available.

Native test revision: the first minimize request did not reveal the desktop, so the current helper explicitly hides the validated OEM root and checks its visibility. Return uses SW_SHOW to show that same window again. Original processes remain running.

The packaged helper is the exact native-tested binary (SHA256 5f2e963a6f855d8a9c8e28c3da7045c418a16d75a3b1bcf7799a32850e1df91b). Its owned timer defers desktop switching until the helper message loop starts; the Return control is prepared and shown first.

Azera splash diagnostic v2 - October 7, 2026

Run from the CE desktop:
  \DiskB\AzeraSplashCheck-v2\AzeraSplashCheck.exe

AUTOMATIC EVIDENCE COPY
Each run creates Azera-splash-results\RunNNNNNNNN beside this executable.
It automatically copies \DiskA3\Isv\MatMessage.dll to MatMessage-installed.dll
inside that new run. Unknown plugin contents are allowed for this evidence
copy. The source is not changed. The report distinguishes a byte-for-byte
verified copy from a missing, unreadable, partial, or changed source.
Capture is limited to 1 MiB; known plugins are smaller. Return the entire run,
including report.txt and MatMessage-installed.dll, for analysis.

START HYUNDAI MEDIA (MANUAL BUTTON)
This button starts \DiskA\application\UComH_New.exe if its process is absent,
waits at least 3 seconds and confirms it remains present, then starts
\DiskA\application\AV\HGAMedia.exe. Existing processes are not duplicated.
Executable size/CRC32 must match the supplied factory backup. The controller
check proves process presence, not complete hardware readiness.
After 6 seconds it checks whether HGAMedia remains running and requests that
its suitable existing window be shown. Start errors, process snapshots, loader
PIDs and window-show results are saved under LAUNCH entries in report.txt.

IMPORTANT: the installed MatMessage.dll is not disabled by copying it. If it
is still present, HGAMedia may load it and reproduce the splash/freeze issue.
A successful CreateProcess does not prove a visible or working OEM menu. This
is a manual fallback attempt, not a persistent boot repair or a guarantee of
camera recovery. No extra navigation app or recovery flasher is launched.
OEM applications themselves perform their usual controller/storage actions.

OTHER BUTTONS
Disable known homebrew preserves the previous exact-byte verified USB backup
and internal rename procedure. It refuses unknown or unreadable plugins and
refuses while HGAMedia is running. No deletion or OEM replacement is performed.
Show existing Hyundai window only works if HGAMedia is already running.
Log for 90 seconds captures repeated process/window snapshots.

Keep the USB connected until collection finishes and the tool is closed.
Do not reinstall Homebrew until a normal restart restores the display and
reversing camera. Special CE startup may intentionally omit OEM processes;
their absence in that mode alone does not explain the normal-boot splash.

Validation: compiled ARM fixture tests and original-ROM CE collection. Actual
car capture, OEM fallback launch and display recovery remain unverified for v2.

AZERA NATIVE ANIMATED SKY MENU

This is a real ARM Windows CE application and optional Hyundai menu plugin.
It shares native CE GDI drawing and animation code between both versions.
There is no HTML, browser engine or external runtime in the app.

Direct USB trial (does not install anything)
-------------------------------------------
Copy the AzeraSkyMenu folder to your USB. From the headunit's CE desktop, open:
    DiskB > AzeraSkyMenu > AzeraSkyMenu.exe
The standalone app opens an 800x480 animated sky menu. Close exits back to CE.
AM/FM/SAT/MEDIA/SETUP select a highlight and play distinct short chiptune
selection sounds. They do not control
radio, navigation, media or settings. The RADIO letters bounce and change size;
clouds drift. Below RADIO, native integer-projected low-poly K.K. Slider loops
a guitar-playing animation. There are no vehicle controller commands.

Use with the already installed Homebrew button
---------------------------------------------
MatMessage.dll is the equivalent native menu plugin. It opens the same scene
from a Homebrew button styled with Hyundai's HDBa1 font, dark fill and cyan border.
It appears in the Radio and Sound headers, beside the clock or screen title.
Return to Hyundai restores the original screen. These routes were tested through
Hyundai's real optional DLL loader inside the original firmware emulator.
The hook also accepts the media app's Clock Setup screen (callback test only).
The main navigation Setup menu is not yet integrated: it is a separate process,
and its initialization currently needs the missing NA_LE.haftlt map lookup file.

AzeraMenuInstall.exe installs/removes the exact NEW DLL through the established
dedicated DiskA3/Isv folder. It refuses to overwrite an existing plugin.
You currently have the earlier version installed. To switch versions later:
  1. On the CE desktop run PreviousVersionRemoval/RemovePrevious-v1.exe,
     choose NO, then YES to confirm removal. If it refuses because the bytes
     differ, try RemovePrevious-v2.exe the same way. These exact old removal
     tools are included in this ZIP. Do not choose install YES in either.
  2. Run this package's AzeraMenuInstall.exe and choose YES to install the new DLL.
  3. Restart normally and tap Homebrew where it appears in the OEM interface.
Keep this package: the new installer intentionally refuses to delete
an old DLL because its bytes differ. To remove the new version later, use THIS
installer and choose NO. Do not rename an executable to install.exe or use the
Hyundai firmware updater. No OS firmware is flashed.

Desktop development preview
---------------------------
In this project on your PC, double-click usb-sky-menu/Start-Native-Preview.bat.
It boots the existing Azera CE firmware under CERF and runs the native executable.
It uses only virtual application files and read-only access to existing DiskA2.
The original Radio, Sound and navigation Agree screens have been rendered;
map navigation remains under investigation.
The standalone homebrew preview runs independently of navigation map initialization.

Testing
-------
Native ARM callback tests cover highlight-only touches, animation, exiting,
reopening, resource cleanup, relocation and failed class/window/timer creation.
The new DLL installer passed the established install/uninstall/error tests.
The standalone app was also visibly rendered and animated inside the original
CE firmware under CERF, with real CE GDI rather than browser rendering.
The real CE message queue also passed five highlight touches, advancing animation
and touch-close cleanup in CERF. The character uses sixteen native-rendered cached poses; RADIO uses cached
outlined glyphs. A 40 ms elapsed-time animation timer targets 25 updates/sec.
Physical car animation speed remains unmeasured. The physical headunit has not yet been tested
with this new animated version.

Selection sounds are embedded 120 ms, mono 8-bit 8 kHz PCM. Native PlaySoundW
plays them asynchronously on input only. No global volume setting is changed.
The PC preview mirrors the app's exact native PCM requests to PC speakers.
This opt-in emulator feature does not emulate the vehicle audio DSP.
Audio driver support and physical car playback remain unverified.

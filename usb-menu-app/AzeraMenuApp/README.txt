AZERA HYUNDAI MENU APP CANDIDATE v2

This uses an optional extension already present in your original HGAMedia.exe:
it loads \DiskA3\Isv\MatMessage.dll and calls MatM_WndProc before dispatching
Windows messages. Our DLL adds a Homebrew button as a child of the original
AV window. Tapping it opens our app window; Return to Hyundai closes that
window. This is a test app with explanatory text, not CarPlay or a new nav app.

It has passed offline ARM tests, including the actual original Hyundai loader
instructions. Appearance and touch behavior on YOUR UNIT remain unverified.
V2 also handles an unset/hidden OEM frame getter: it follows the queued
menu window and checks visibility, size and process ownership.
The button is intended to appear at the bottom right of the radio/media
screen. It is a temporary native button inside that window, not a redesigned
factory menu or a new tile in every navigation/settings screen. It occupies
140x44 pixels; the physical test must check overlap with existing controls.

INSTALL / TEST
1. Copy this AzeraMenuApp folder to the USB root.
2. Enter your existing Windows CE desktop, and launch:
   \DiskB\AzeraMenuApp\AzeraMenuInstall.exe
3. Choose YES. The installer creates a NEW \DiskA3\Isv folder, writes ONLY
   MatMessage.dll, flushes it and reads it back byte for byte. If that folder
   already exists, it refuses the install instead of overwriting anything.
4. Close the installer. Restart the head unit normally into Hyundai's UI,
   leaving the USB connected to collect the optional runtime log.
5. While parked, open the radio/media screen and look for Homebrew at the
   bottom right. Tap it, then tap Return to Hyundai. Check whether the button
   is readable and whether it covers an existing control. Take a photo of
   both the button on the Hyundai screen and the opened app.
6. Return all Azera-menu-install-*.txt and Azera-menu-runtime-*.txt files
   from the USB root, plus the photos or your observations.

IF V1 IS ALREADY INSTALLED
Remove v1 using the installer from the v1 ZIP first, then install v2.
V2 deliberately refuses an existing Isv folder and a differing v1 DLL.

REMOVE / ROLLBACK
Use the same CE desktop method and run AzeraMenuInstall.exe again. Choose
NO, then YES to confirm deletion. It removes ONLY a byte-identical copy of
this package's MatMessage.dll and removes Isv only if empty. It preserves
foreign/modified files. Restart normally afterward to stop loading the plugin.
The current Hyundai process may hold the DLL open. If removal reports that
it is in use, use your existing desktop boot method (with Hyundai's media app
not running) and retry. Do not force-stop system processes.
If normal UI startup has trouble, return through that same desktop method
and remove this plugin. Keep this installer for its exact-file uninstall.

SCOPE
No OS flashing, original executable replacement, registry modification,
partition-protection change, controller command or DiskA2 map-drive access.
The installed DLL is automatically loaded by the existing OEM optional hook;
this is why it can affect the real menu, unlike the previous desktop proof.
Runtime logs go only to fresh USB files. Logging is optional: lack of a USB
does not disable the button. Input messages are left unchanged and the
original Hyundai dispatcher still receives them. The plugin runs within the
Hyundai media process, so a plugin fault could affect that process.

MatMessage.dll beside this README is an analysis/test copy. The installer
contains the same bytes. Do not try to open the DLL like an executable or
rename it to install.exe; install through AzeraMenuInstall.exe instead.

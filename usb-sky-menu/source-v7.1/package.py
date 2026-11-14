from pathlib import Path
import hashlib,json,zipfile
ROOT=Path(__file__).resolve().parents[2];BASE=ROOT/'usb-sky-menu';OUT=BASE/'AzeraSkyMenu-v7.1'
note='''INSTALLER USB LOG REPAIR v7.1
The Homebrew app is unchanged from v7. Extract the AzeraSkyMenu-v7 folder
to the USB root, preserving this folder name for the Wi-Fi helper path.
The installer skips existing USB log files before CREATE_NEW, tries a log
beside the installer if root creation fails, and gives a short stage/error
dialog on failure. Logs are never overwritten. A failed write or flush
still stops installation. The physical cause of the reported error remains
unconfirmed until retrying on the headunit.
If using the already prepared USB, run AzeraSkyMenu-v7/AzeraMenuInstall-USBfix.exe.
Choose YES to install after any old version has been removed through the
existing CE desktop method. NO removes the exact same v7 plugin. This repair
does not change the installed DLL or its removal identity.
30 actual ARM installer cases passed; physical retry is still required.
'''
(OUT/'INSTALLER-USB-FIX.txt').write_text(note)
archive=BASE/'AzeraSkyMenu-v7.1-USB.zip'
with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED) as z:
 for f in sorted(OUT.iterdir()):
  if f.is_file():z.write(f,'AzeraSkyMenu-v7/'+f.name)
 for f in sorted((BASE/'PreviousVersionRemoval-v7').iterdir()):
  if f.is_file():z.write(f,'PreviousVersionRemoval-v7/'+f.name)
with zipfile.ZipFile(archive) as z:
 assert z.testzip() is None
 assert z.read('AzeraSkyMenu-v7/MatMessage.dll')==(BASE/'AzeraSkyMenu-v7/MatMessage.dll').read_bytes()
 assert z.read('AzeraSkyMenu-v7/AzeraMenuInstall.exe')==(OUT/'AzeraMenuInstall.exe').read_bytes()
report={'package':str(archive),'sha256':hashlib.sha256(archive.read_bytes()).hexdigest(),'bytes':archive.stat().st_size,'pluginUnchangedFromV7':True}
(BASE/'v7.1-package-validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

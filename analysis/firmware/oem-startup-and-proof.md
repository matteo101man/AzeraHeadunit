# OEM startup tracing and first reversible application proof

These findings come from offline ARM disassembly of the supplied files and
ROM modules recovered from the successful dump. Addresses below refer to
the reconstructed analysis PE images, not physical flash offsets.

## Startup and write protection

`AutoStartUp.exe` main at 0x11CF8 calls protection helper 0x11B90 and GPIO
helper 0x11894. The protection helper skips its work if
`\DiskA3\writable.cgf` exists. Otherwise it opens DSK1:, selects Part00 and
Part02 and sets their attributes to the current value OR 2. It does not
select Part01. The collector's PARTINFO layout identifies Part00 as DiskA,
Part01 as DiskA3, Part02 as DiskA2. Decoding DWORD attributes at offset 288
gives 0x10 for each in that captured report; the byte at 292 is partition
type (6, 6 and 11 respectively), not its attributes.

DiskA3 is therefore the candidate for a separate application test. Actual
write permission and persistence must still be tested. The proof does not
create writable.cgf or change partition attributes.

GPIO helper opens GIO1: and sends DeviceIoControl 0x220C0C with input DWORD
2 and a DWORD output. If the resulting mode equals 1, startup waits and
tries to copy AVNRecovery.exe from DiskB first, then DiskA, to Temp before
launching it. The hardware input corresponding to this mode is unresolved;
it is not an established user-facing recovery gesture.

Normal-path helper 0x11A18 checks for `\DiskA\install.a` and
`\DiskA\Application\UComH_New.up`. It deletes the current UComH_New.EXE
and moves .up to .EXE. No old-file backup occurs in that helper. This
mechanism is unsuitable for the first reversible proof.

## Recovery has controller side effects

AVNRecovery window procedure at 0x112AC, WM_CREATE branch 0x1137C, opens
MIM1: and sends the bytes E0 01 64 through WriteFile at 0x113B8 onward.
Its diagnostic text identifies MICOM FACTORY MODE. It waits 3 seconds and
delegates to a copied install.exe with `/emergency` and an Explorer fallback.
Consequently AVNRecovery must not be used as a harmless launcher test.
The proof does not invoke it or send any controller command.

## Normal installer handoff remains incomplete

UComH_New checks for DiskB/install.exe at 0x131AC. The helper around
0x1A5F0 copies the USB installer to Temp/install.exe; helper 0x1A6A0 calls
CreateProcessW with a null command line. Separate code around 0x137B0
reads seven bytes of install.nfo and checks for map.hdr. Its install.nfo
presence flag is set on successful open; the traced path does not establish
successful complete input reading. This is not proof of a signature check
or a validated manifest format. The required seven bytes and the full UI
handshake remain unresolved. No guessed install.nfo is supplied.

The recovered COREDLL confirms the supplied Gen20 updater's traced B000FF
comparison uses memcmp and rejects equal-result zero. That path must be
understood or repaired before treating that flasher as a reliable OS route.
See successful-dump-findings.md and coredll-memcmp-validation.json.

## Deliverable and limits

`usb-update-proof/AzeraUsbProof-USB.zip` contains a manually launched CE
ARM installer with an embedded 3,072-byte application. It installs only into
a freshly created `\DiskA3\AzeraHomebrewProof` folder, verifies the file
byte for byte, and offers deletion only for the exact matching application.
It never overwrites a preexisting folder and preserves any foreign files.
Every run creates a fresh UTF-16 USB log. It uses no raw I/O or registry APIs.

The native PE code passed the mocked CE filesystem scenarios recorded in
emulation-validation.json, including relocated execution, strict alignment,
installation, process launch, exact-file removal, write/flush/read errors,
file conflicts, changed files, locked files and map-drive confinement.
Imported API names were checked against the actual recovered COREDLL exports.
This is not a physical-device result or proof of OS update/recovery support.

The owner's remaining experiment is install, normal restart, launch the
internal copy from DiskA3, then uninstall and return the USB logs. A successful
result proves persistent, reversible application installation from USB;
it does not establish an OEM update package or an OS flash.

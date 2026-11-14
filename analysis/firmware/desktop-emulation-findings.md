# Desktop emulation findings

## Physical menu result returned

The owner reports Homebrew appears at the bottom right of the Hyundai agreement
screen after restarting the car, and nowhere else. Returned logs copied unchanged
to analysis/device-results record fresh DiskA3/Isv installation and byte-for-byte
readback; runtime reports the OEM callback, acceptable frame, and button creation.
There is no APP-created record. Do not claim the app window or integration into
radio/media screens was physically verified. The installer log's v1 wording alone
does not identify which plugin build ran.

## Working desktop application tools

desktop-emulator/Start-Azera-Workbench.bat starts the local Flask workbench.
It decodes the owner's GCF packages, renders recovered navigation layouts, browses
original artwork, provides a graphical homebrew project editor, compiles an ARM CE
DLL and executes its callbacks using Unicorn plus a small simulated CE API layer.
This is application emulation and resource rendering, not complete firmware boot.

The native sample app's open → settings → back → close → reopen paths pass actual
ARM execution and strict-alignment checks. Original menu DLL open/close also passes.
Repeated compilation while a preview is alive exposed Windows file-mapping locks;
the PE loaders now release mappings after copying bytes. A regression test covers
rebuilding with the old emulated instance alive. No original binary was changed.

All 188 GCF shots parsed to their declared end: AV 57, BT 24, NAVI 107. AV/BT shots
contain root records only. NAVI has 106 layouts with additional control records
and one runtime map root. All 1,792 table-addressed bitmaps decoded successfully.
All 564 English LCS strings decoded, but GCF numeric placeholders (e.g. 803) are
not the corresponding LCS IDs; exact runtime localization binding is unresolved.
They are hidden by default rather than replaced with invented labels. Readable
catalog names expand recognizable OEM identifiers and retain the original name.
They are descriptive aliases, not verified exact text visible in the car.

GCF header: u16 magic 0x2001; four u16 values at offset 12 give shot table/count,
resource table/count; u32 values at 20/24 give shot/resource data bases. Each table
entry is GUID(16 bytes) plus relative offset(u32). ST section: signature, u16
record count, u32 payload bytes. Each record has 76 fixed bytes followed by packed
TLVs (u8 type, u16 length, bytes), then GUID references. Counts at bytes 73/74 are
reference/TLV counts. Geometry at 12 is four signed u16-sized fields interpreted
as x,y,width,height. RC bitmap: signature + type byte, u32 payload size, two u16
nominal dimensions, then BMP. Actual BMP dimensions can differ from nominal ones.

Parser source: desktop-emulator/source/resources.py. gfile.dll's original
gcLoadGSection path (analysis VA 0x10004944) and internal record parser (0x10002548)
support this layout. Original gfile DLL remains unchanged.

## Full firmware boot experiment

CERF upstream: https://github.com/gweslab/cerf
Own-ROM guide: https://github.com/gweslab/cerf/blob/main/docs/website/content/articles/own-rom.md

Official release 6.7 is extracted under analysis/emulator-tools/cerf-6.7. Only the
owner's verified original-os.nb0 was provided; bundle repositories and networking
were disabled. It parses all 189 modules/75 files, places the OS at PA 0x80001000,
then exits with an unregistered access at PA 0x8FF00000 before useful guest boot.
Log: analysis/emulator-tools/cerf-6.7/azera-boot.log.

The stock OMAP3530 EVM maps two non-contiguous 128 MiB RAM banks (PA 0x80000000
and 0xA0000000). The actual Azera OEMAddressTable is recovered at ROM file offset
0x9B7C, physical 0x8000AB7C. It starts with KVA 0x84000000 → PA 0x80000000,
size 0x100 MiB, i.e. contiguous 256 MiB RAM. There are 13 mappings total.

A workspace-local CERF source copy (upstream commit
a368d557698eb1007f66c12c916e08367c6f9ec7) now has conditional CERF_AZERA_OAT
mapping/stack changes. This retains EVM peripheral implementations and is an
experimental memory-map port, not a complete Hyundai board. The networking-free
build uses CERF_OFFLINE and the original NullNetworkBackend; no libslirp service
is compiled, so this build cannot network even if a config asks for it. This
avoids building unrelated networking dependencies for an offline boot experiment.

Host compiler: installed VS2022 v143, Release/Win32. Build output/log and subsequent
boot results are recorded separately when available. No guest ROM patches are
written to original samples. Guest additions, if later enabled, alter only the
emulator's in-memory ROM, not original-os.nb0 or the car.

Unresolved full-board requirements include actual boot argument expectations,
Hyundai storage/controller/MCU devices, clock/peripheral details and availability
of DiskA application files inside an emulated CE guest. A successful parser or
memory-map build alone is not evidence that all Hyundai menus run.

## Original kernel boot result, 2026-10-06

The offline Release/Win32 CERF_AZERA_OAT build completed successfully. A bounded
boot of the unchanged original OS reaches the Windows CE ARM kernel banner and
the Hyundai Autonet EVM3530 kernel banner. Micom receive/transmit threads start.
This is actual guest ARM execution, not just ROM parsing.

The boot then encounters moviDisk controller reset/command timeouts and card
reset failure. It terminates with an unsupported SDMA halfword write at physical
0x48056164. Current MMC emulation has no real card responses/data backing.
No CE desktop or Hyundai menu has appeared. Guest additions remain disabled;
networking is disabled. Original ROM SHA-256 remains
3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c.

Evidence: analysis/emulator-tools/azera-ported-boot.log,
azera-ported-console.txt and azera-ported-boot-result.json. Reproducible build
entry point: analysis/emulator-tools/build-azera-cerf.ps1. Further work requires
documented MMC/SDMA peripheral behavior and virtual storage before assessing
whether the OEM applications run. Kernel progress does not establish menu fidelity.

## Jev capabilities and limits

Reviewed https://docs.typesafe.ai/introduction and its coding-agent, state, API and
model-limitations pages. Jev is a text-only decision model returning Choice,
Score and Noul answers; it does not generate code or free-form names. Suitable
optional uses here: select among candidate descriptive labels, categorize strings
or logs, and rank relevant text evidence. Confidence remains a model estimate.
Runtime observations, decoded bytes and instruction traces establish facts.

It cannot inspect the recovered PNGs directly, replace ARM/CE emulation, derive
missing peripheral behavior from no evidence, or establish exact numeric address
relationships reliably. Recognizable identifiers are best expanded deterministically.
The supplied API key has not been used or stored in files or app code.

## 2026-10-06 continuation

Jev has now been used, with the owner's authorization, for text-only review of
188 recovered screen identifiers and selected boot events. Cached categories are
supporting evidence rather than verified OEM titles. Readable display names expand
firmware identifiers; unknown runtime titles keep numbers/acronyms. No firmware
IDs or compiled app symbols were renamed. Six workbench ARM/resource cases pass.
The key is not saved in files or sent to the browser.

The experimental CERF source now handles SDMA halfwords, MMC software reset and
no-card command results, external DUART registers with stride 2, GPTIMER4, and
two four-word DSP mailbox FIFOs. The fifo-ga test reaches the 40-second configured
timeout without a fatal unsupported MMIO operation. Device initialization remains
incomplete: moviDisk initialization fails with no backing card and its guest driver
aborts on a null pointer; gyro I2C address 0x48 times out; DSP has no peer execution
or reply model. The CE desktop and OEM menus are still not visible. See
../emulator-tools/azera-fifo-ga-boot.log and azera-fifo-ga-boot-result.json.
The ROM hash is unchanged. The application test uses a separate mutable copy of
DiskA only, never DiskA2. This remains an experimental full-machine boot, separate
from the functioning resource browser and homebrew ARM callback preview.

## Active goal continuation: IVA boot path

Latest evidence: azera-iva-mmu-boot.log. The I2C NACK/IRQ fix removes five-second
absent-gyro waits. IVA DPLL mode-dependent lock status removes a DSP-driver
infinite loop. Two explicitly used DSP RAM windows and the MPU-facing IVA MMU
reset/eight-entry TLB now allow the driver to copy its embedded DSP program and
configure six translation entries. The boot handshake requests ABCD5678 and
expects 5A5A7C7C at shared buffer +0x804. No DSP engine supplies that reply;
the driver times out after three attempts, then device initialization continues.
The next unsupported access is the ISP1582 USB function controller at
PA 0x20000018 (ISP1582Function.dll PC C08A23D4). Its recovered bus uses stride-2
byte accesses. No graphical screen or OEM menu has been verified yet.

Primary references: TI-authored Linux OMAP3 device tree (I2C IRQs 57/61,
IVA MMU PA 5D000000, eight entries); TI OMAP PLL initialization code;
Linux OMAP iommu register definitions; NXP ISP1582_7 datasheet (Rev 07,
22 September 2008) for the next device. All modifications affect the host model
and virtual guest only. Original ROM hash and owner backups remain unchanged.


### 2026-10-06: USB initialization fixed; original CE desktop reached

Previous naming turn made display changes; this goal continuation advances full firmware boot.
A disconnected ISP1582 register model at PA 0x20000000 now supports the recovered
byte/stride-2 reset, scratch, chip ID and endpoint initialization sequence. The apparent
Sleep(1) stall was another scheduled thread: musbotg.dll at C0893B2C polled MUSB
EP0 CSR0 FLUSHFIFO (0x100) indefinitely because byte writes retained that command.
Added completion of an empty EP0 FIFO flush across word/half/byte writes, confined
to the Azera build. Removed upstream's all-zero halfword CSR shortcut for Azera;
no USB device replies or fake packet success are generated. Timer/IRQ and USB PC
traces established this path, and azera-musb-flush-boot.log proves the sleep returns,
ISP scratch check succeeds and GWES starts.

The first GWES failure was the display helper reading body size zero. Official
CERF 6.7 guest binaries (release commit 90987af) use body PA F0010000, framebuffer
F0100000 and DMA F2100000; newer host source had moved those windows. A diagnostic
staged-stub patch proved body loading then failed at DMA. That experiment was removed;
final host address-map constants match the unmodified 6.7 guest ABI in CERF_AZERA_OAT.
New host-only NIC/autorun pages moved to F0030000/F0031000 to avoid the body region.
Official old guest header retained as analysis/emulator-tools/cerf-6.7/guest-address-map-90987af.h.

azera-guest-abi67-boot-result.json confirms no fatal, fresh screenshot, original ROM
SHA256 3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c.
azera-guest-abi67-screen.png visibly shows the real Windows Embedded CE 6.0 desktop
at 800x480. Guest display and shared-folder AFS initialize; virtual DiskA mounts.
OEM startup logs AVNRecovery copy errors 3/2 and runs Explorer. OEM menus not reached.
The legacy guest predates the host autorun page: host now sends configured application
paths using its existing guest Task Manager RUN protocol after 10 guest seconds.
Next test launches the original HGAMedia.exe through the real CE process loader.
Map disk DiskA2, original backups and physical installation remain untouched.


### OEM media and controller launch tests; animated app preview (2026-10-06)

The full-firmware goal remains active; this turn is progress, not a blocked turn.
Legacy host autorun successfully uses the official 6.7 guest task-manager RUN
protocol. azera-oem-media-launch-boot.log logs HGAMedia Program started and
HGAMedia Create complete, but also UComH not found; its fresh screenshot still
shows the CE desktop. azera-oem-controller-launch-boot-result.json confirms
UComH_New.exe launch success with no fatal; its fresh screenshot still shows
CE desktop. The controller path produced no useful startup diagnostics. Do not
claim OEM menu completion from CreateProcess success. Next useful action: collect
real guest process/window snapshots, then trace UComH startup/activation and
missing controller handshake. test_azera_boot.py --startup controller selects the
original DiskA/application/UComH_New.exe; default media selects AV/HGAMedia.exe.
No fabricated OEM messages, registry boot-mode edits or physical flashing added.

Owner requested parallel animated homebrew UI based on uiinspiration/Capture.PNG.
Worker completed desktop-emulator/web/homebrew.html at local :8765/homebrew.html,
separate native/animated/MatMessage.dll and source/animated/scene.c. Actual ARM
callbacks implement timer animation, GDI drawing and highlight-only touch selection;
browser renders/interpolates native frames and approximates fonts. Rounded menus,
cyan glow, drifting clouds, bouncing/scaling RADIO letters. AM/FM/SAT/MEDIA/SETUP
have no functional actions. verify_animated.py covers 200 frames, GDI lifetime,
inert selections and close/reopen; existing verify.py also passes. Browser controls
verified and screenshot animated-homebrew-preview.png captured. This is a separate
development DLL, not a car install package. Worker restarted local server session9729.


### Controller startup traced; real UART transmit IRQ repaired (2026-10-06)

Full firmware emulation remains active; this is a progress turn. The previous
process-controller run completed normally at its configured deadline: UComH_New
had three threads and no window. Read-only instruction-validated PC traces now
identify WinMain, configuration loading, controller state entry and MIM_Write.
They show successful systemCfg.xml parsing, then a stall at AN_SYS_ALIVE send.
Original omap2430_micommgr_cdp.dll MIM_Write is C0934E70; the driver frames the
3-byte command into 6 UART bytes, then waits for its TX-done event. Its live UART
register VA D04C0000 maps to physical 4806A000. Recovered MicomMgr registry assigns
IRQ72. The prior OMAP UART model always returned IIR=no pending interrupt.

Azera-only UART1 now models enabled PIO transmitter-empty IRQ72: enabling THR IRQ
or completing an immediate TX arms it; reading its IIR clears the source. No
Micom response/ACK or OEM application message is fabricated. Other UARTs and
non-Azera builds retain prior behavior. TX timing remains instantaneous and
RX/Micom peer communication was absent in this TX-only test. A later opt-in
experimental peer is described in the October 6 context entry. New IRQ state is saved/restored.

azera-micom-tx-irq-boot.log proves the real MIM_Write returns, the controller
initializer returns, RegisterClass/window creation succeeds, and UComH enters
its message loop. Guest window enumeration now reports hidden UComH hwnd70022EE0,
pid05350002. No visible Hyundai menu yet. Controller-only 50-second run has no
fatal and a fresh screenshot. test_azera_boot.py --startup hyundai now requests
both original UComH_New and HGAMedia through the existing real CE process loader.
The original ROM SHA256 stays 3e71b7a72255a7688926314886c76b232c0c39ebaf514cd7c09866d6f996497c;
map disk DiskA2, physical device, USB packages and original backups untouched.


Combined startup result: azera-hyundai-with-controller-boot.log confirms both
real CE loader requests succeeded, UComH has 3 threads and HGAMedia 17. Unlike
prior media-only runs, no UComH-not-found error occurs. Enumeration shows hidden
UComH, BASE, MemoryWnd, IDC_SHOT_BLACKCURTAIN/BLACKBOX/HMIPOPMESSAGE,
HMIMessage, HMIVolume and IDC_SHOT_CHMICLOCKOSD. Screenshot still CE desktop;
therefore OEM menus remain unproven. Actual controller forwards its initial
system protocol to media (E0/31 state11 and E0/12 data0) without host injection.
The controller's HandleNaviShowAgree path follows a navigation-ready notification;
next test adds original HMA2Navi via --startup navigation. That uses only the
virtual DiskA share; absent DiskA2 is not mounted or read. A later startup model
will need the board/Micom state that selects a visible mode, based on evidence.


Navigation-inclusive run completed: azera-hyundai-navigation-boot-result.json
reports the 55-second configured timeout, no fatal, fresh screenshot, unchanged
ROM hash. Actual original HMA2Navi logs NAVI app start at t29.10s; process snapshot
shows two threads. It has no enumerated window at t41.56s. Screenshot inspected:
still CE desktop. UComH and HGAMedia windows remain hidden. Static disassembly of
original HMA2Navi saved in analysis/HMA2Navi.exe.arm.txt/.refs.json for the next
startup trace (PE entry D0384, NAVI app start literal at129F0). Next action: trace
navigation initialization after that startup log and controller display-mode
prerequisites, then model required UART/Micom boot state from recovered protocol
rather than force-showing resource screens. This turn is concrete progress; goal
is still active, not blocked and not complete. All child processes from bounded
firmware tests have terminated normally at their configured deadlines.


### Navigation initialization narrowed to a CE scheduling call (2026-10-06)

This continuation is progress: instruction-validated read-only traces now cover
HMA2Navi startup. navigation-init-trace (65s) proves ewclass.dll loads,
InitShotList completes, and NaviCfg.inf parses. navigation-config-init (55s)
proves Model.bin reads/model HG recognized, language initialization falls back to
English, then the last startup boundary is 125DC. navigation-priority (50s)
locates the exact call: 125F0 -> CF6E4 -> original COREDLL SetThreadPriority,
handle41 (main/current pseudo handle), priority4. Its import resolves40028C1C.
navigation-priority-call (50s) proves the real CE helper returns to40028C38 then
enters kernel trap F101FBF0; it has not reached40028C54 or Navi125F4 at timeout.
Other original threads successfully use this same priority wrapper. Do not patch
out the API or claim it is the root cause: it may deschedule the navigation thread
while higher-priority initialization still runs.

Periodic CPU samples after navigation enters the call often occur in kernel
840511E8/840512xx/840518xx byte/nibble decompression loops, later C00728E0.
A longer navigation-long-startup 180s bounded boot is being observed to determine
whether initialization eventually yields. No restart due to an observation timeout.
All shorter runs completed at configured deadlines, no fatal, unchanged original
ROM SHA256, fresh screenshots still CE desktop. No menus proved yet. New traces
are read-only and compiled only in the Azera port. Map paths appear in the original
NaviCfg.inf, but DiskA2 remains absent/unmounted; no bulky map files read.


Long-run/comparison outcome: navigation-long-startup completed 180 wall seconds,
no fatal and fresh CE desktop screenshot; navigation never returned from its
priority4 call while media ran periodic requests. navigation-first launches
UComH -> HMA2Navi -> HGAMedia via real CE loader. This makes the priority call
return and reaches InitNaviMngr, InitHcs, and InitNavi_Step1. HMA2Navi now has
7 threads. Map initialization then repeatedly returns -1015, no Navi window.
Startup ordering is a demonstrated dependency, not a fixed kernel API defect.

Owner asked whether excluding DiskA2 breaks navigation. Read-only map-path trace
provides direct proof: navigation-map-path logs validation of
/DiskA2/MAP/MAPDATA/NA_LE.hafp at1ED948, FindFirstFileW returnsFFFFFFFF at1EDA08,
and1EDA20 has r4=FFFFFC09 (-1015). Static1ED948 converts the ASCII filename to
UTF16 and FindFirstFileW failure sets that exact error. It is thus a missing map
file, not a conjectured DSP error. Navigation retries rather than completing its
normal UI startup. DiskA2 was not read or mounted. Asked owner whether existing
DiskA2 may be exposed read-only without copying, or should stay excluded; previous
request to avoid bulky maps is preserved pending reply. This preference is relevant
to actual full OEM navigation initialization; do not replace maps with fabricated
success responses. Full-firmware goal remains active, visible menus unverified.


### 2026-10-06: read-only DiskA2 authorization and host mapping
Owner explicitly authorized existing DiskA2 read-only in the emulator, with no
map copying. Host folder-share resolver now maps virtual
DiskA/__maps_DiskA2 directly to My Device/DiskA2 and rejects all path mutations
(create, writable open, mkdir/rmdir, rename source/destination, delete, attributes).
Read handles use GENERIC_READ, so host WriteFile and SetEndOfFile cannot alter them.
External tree reparse points are rejected. Only disposable virtual-DiskA NaviCfg.inf
has DiskA2 paths aliased; original config/maps and ROM are unchanged.
Bounded boot helper gains --readonly-maps. Production path resolver compiled in
host fixture harness: direct read, write/EOF rejection, alias mutation, normalized
case/path handling, traversal bounds passed (test_readonly_map_policy.py).
Inventory: existing DiskA2 has 56 files totaling 3,927,622,057 bytes. Main map path
NA_LE.hafp is absent; NA_LE.hafp01=728292936 bytes, hafp02=795965232 bytes,
hafp03=0 bytes. Both numbered files begin independent zlib blocks; do not assume
simple concatenation or invent missing map headers. NA_LE.haftlt also absent.
Full host rebuild/firmware retry is pending at this entry; no OEM menus claimed.


Read-only DiskA2 boot results: full host build passed. Baseline
azera-navigation-readonly-maps ran60s, normal configured exit124, nofatal,
fresh screenshot inspected: CEdesktop, OEMwindows stillhidden. Actual
FindFirstFileW maps to original My Device/DiskA2/MAP/MAPDATA/NA_LE.hafp,
host attrsFFFFFFFF and OEM -1015 persist because that file is absent.
Diagnostic-only virtualconfig primary NA_LE.hafp01 ran50s, nofatal. Original
FindFirstFileW returns a valid handle; subsequent host opens reach actual numbered
file (attrs20). Initialize_MI_1 now reports error(-1), with same desktop screenshot.
Static1E5000 reads first32bytes through direct ReadFile wrapper1EF7E0 and requires
an ASCII version string of20or23characters; numbered files start binary04/00,
so they are not valid direct primary-map substitutes. No header fabrication,
concatenation or original renaming attempted. Diagnostic cfg was restored to
original NA_LE.hafp name under readonly alias after test. Boot helper now restores
that name after optional --map-primary diagnostic as well.
map-backup-integrity.json lists missing configured primary NA_LE.hafp and
NA_LE.haftlt, available region/traffic/index and numbered parts. Goal remains
active: genuine visible OEM menus not yet reached. Missing primary map is the
next confirmed navigation dependency; MCU/DSP hardware states also remain open.
Policy fixture additionally proves read/write junction bypass rejected.


### Targeted primary map collector requested by owner
Owner asked for another program to specifically grab NA_LE.hafp. Completed
usb-map-collector/AzeraMapGrab-USB.zip: manual ARM CE executable AzeraMapGrab.exe.
Reads only exact DiskA2/MAP/MAPDATA/NA_LE.hafp; metadata-only bounded listing
of numbered maps, no bulk data copying. Writes only new numbered DiskB
Azera-map-backup runs, with full error report, cancellable aligned64KiB stream,
free-space preflight, source size checks and USB readback CRC32 verification.
Partial output is promoted to NA_LE.hafp only after verification. No original
changes, installer, registry writes or storage IOCTL.20actualARM Unicorn cases
passed; all28imports+optionalspaceAPIverifiedoriginalCOREDLLexports. Package
contents/testzip/hash verified. Physical run pending owner. Emulator goal remains
active; visible Hyundai menus are still unproved. Ask owner to bring back the
whole Azera-map-backup folder even if source missing/locked.


### Native animated app and newly returned primary map
Owner requested deleting standalone HTML and building/testing actual Azera app.
Removed desktop-emulator/web/homebrew.html, homebrew.css, homebrew.js and their
link/API routes. Workbench restarted with its original Scripts/python.exe runtime;
root/status200, deleted-page/routes404 verified. Other resource/project tools kept.
Native scene now shared by standalone ARM CE AzeraSkyMenu.exe and MatMessage.dll;
new USB package usb-sky-menu/AzeraSkyMenu-USB.zip, original usb-menu-app unchanged.
Touch Close/Return added, all five reference buttons still only select highlights.
Real original CE firmware under CERF visibly runs and animates native standalone.
Initial real rendering showed black sky-band pen edges and taskbar overlap; fixed
using native FillRect and topmost standalone window. Fresh native-sky-fillrect PNG
inspected: clean800x480sky,cyanFMhighlight,RADIO/clouds and fullyvisibleClose.
Native CE selftest (same EXE renamed AzeraSkyMenuTest.exe ONLY in virtual DiskA)
posts touches through actual CE message queue: all5highlightPASS,animationPASS,
close/GDIcleanupPASS and final RESULTPASS in native-sky-ce-interactions-fixed log.
Initial selftest filename guard length19 was incorrect; corrected20 and reran.
Do not count the first inactive diagnostic as passing. Native msgloop Unicorn
106paintframecases at2bases and class/window/timer failurecases pass. DLL200timer
callback tests pass; installer23cases plus originalv1preservation both choices pass.
Native package byte checks/testzip verified. New installer refuses existingv1;
README says remove old plugin with ORIGINAL matching installer before new install.
Start-Native-Preview.bat provides up to10minrealCEpreview. Nothing installed oncar.

Owner then returned Azera-map-backup/Run00000001. Actual successful physical
collector result: NA_LE.hafp806759196bytes, CRC32 4B541A58 matches device readback
report and host streamingCRC, SHA256545ca31af0ce59ccfe046f59c399547c26664ae7f65134255b0d2ffd8c8940fe.
Header FORMAT_VERSION_03.01.02, DATA_VERSION_2012.04.13.22 (matches expected
primary format0x30102 in static navi init). Device inventory also shows
NA_LE.hafp03 size0x23D61260=601231968bytes, whereas original desktopcopy is empty;
additionalpartmaymatterlater, not yet requested/collected. No assumption it blocks
startup. Added typed azera_readonly_map_primary config override to host share:
only exact virtual MAP/MAPDATA/NA_LE.hafp resolves to new backupfile; all other
maps remain existing DiskA2readonly. No bulkcopy/junction/originalwrite. Resolver
fixture tests now include overlay read resolution and mutationdenial; passed.
Full host rebuild running session91591 at entry; do not launch oldhostbeforebuild
finishes. Next test navigation-first --readonly-maps with primary override.
Original Hyundai menu goal remains active, no visible original OEM menus proved.


### Verified primary map accepted by native navigation (2026-10-06)
The new CERF build completed successfully. navigation-primary-restored boots the
unchanged ROM and original controller/navigation/media binaries with maps exposed
read-only. Primary version validation returns zero at 0x1DE5A0; map initialization
returns zero at 0x1DE64C. InitNavi_Step1, CreateMapDisplay, LoadLanguage and
SHOT_MAP/SHOT_OSD/SHOT_LEVEL/SHOT_RUT_115/SHOT_OSD_2 follow. Missing haftlt lookup
continues rather than stopping this startup. All OEM windows remain hidden;
the fresh screenshot shows the CE desktop. No crash was reported in the bounded
75-second run (host exit124 is the configured deadline).
Static main code at 0x12B20 logs 'navi app end ... 1' BEFORE entering its
hmiGetMessage/hmiDispatchMessage loop at 0x12B44 onwards: this log is not process
termination. Navigation remains alive with eight threads. A null destination
window is logged by the interprocess send routine at 0x971F0 after startup;
its causal role in hidden windows is not yet established. Media-first comparison
is being tested separately. No OEM success messages or forced visible windows
were injected. Original Hyundai menus remain unverified.

The navigation-media-first-restored comparison also completed its75-second
deadline with no fatal report and a fresh CE-desktop screenshot. Starting media
first reproduces navigation's earlier suspension around its priority API, before
map initialization (two Navi threads, no InitNavi_Step1). Returning the primary
map does not resolve that separate startup-order dependency. Navigation-first
is still the most advanced verified sequence. Both test reports/logs/screens
are saved in analysis/emulator-tools. No further car collection is required on
the basis of these two tests alone.


### Current verified OEM screens and remaining navigation failure (2026-10-06)
This section supersedes the earlier intermediate statements that no OEM screens
were visible and that the missing lookup did not block navigation initialization.
Original Radio, Sound and Caution / Agree screens are visibly verified, with
screenshots and validation records under desktop-emulator. The returned primary
NA_LE.hafp is accepted, but the later NA_LE.haftlt traffic lookup is absent.
The navigation-controller-agree trace returns -1015 (FFFFFC09) at original
0x12648 after InitNavi_Step1 and branches out before InitMapStep2/Step3.
The navigation process still enters its HMI message loop; that does not prove
its remaining menus are accessible. Azera-navigation-map-backup is not present.
The targeted collector remains usb-navigation-map-collector/AzeraNavMapGrab-USB.zip.

Clock Setting is now visibly verified through the original HGAMedia application.
Original LibSystem 0x103460 passes E0 opcode 0x75 to 0x10297C; payload 0x02
produces clock event 0x7D. Original Media's handler opens ShowClockSetup.
CERF's explicitly enabled MCU-preview input CLOCK supplies E0:75:02 through UART;
no OEM code patches, forced windows or synthetic HMI dispatch calls are used.
Live input sequence 2 opens Clock Setting; touch sequences 3/4 disable GPS Time,
5/6 increment hour, 9/10 select 24h, 11/12 Done return to Radio. Sequence 13
reopens Clock Setting and retains the 24h selection. The emulated RTC does not
retain the edited hour; physical clock behavior is not tested.
Evidence: desktop-emulator/original-clock-validation.json, three clock PNGs,
analysis/emulator-tools/azera-original-clock-live-boot.log. The browser firmware
preview now includes a Clock control. NativePreview's verified-screen metadata
includes Clock Setting on the next server reload. Current live run is left intact.
Original ROM and the USB app package hashes remain unchanged. This is progress,
not completion of the original goal to see all firmware menus.

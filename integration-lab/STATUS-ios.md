# iPhone emulator and actual ARM USB driver checkpoint

The missing Apple SDK has now been obtained through the user's signed-in
official download page. Xcode 27.1 is preserved under `D:\AzeraEmulators\ios-tools`
with download size/hash metadata. The private xtool SDK installation completed,
and the full SwiftUI/CoreBluetooth companion compiled to an unsigned IPA with
iOS 16 minimum. `phone-bridge/iphone/build-validation.json` records the exact
IPA and source pins. The companion is installed, signed inside the VM and
verified in the foreground; its SwiftUI form renders at 448 x 932. The app now
distinguishes CoreBluetooth states, and the VM explicitly reports unsupported.
This is UI/runtime proof, not an iPhone BLE connection or file-transfer proof.
`ios-companion-validation.json` records the runtime result. Its optional AX tree
capture may time out; the screenshot and foreground checks are separate evidence.
The previous guarded VM was shut down before SDK extraction/compilation; its
host and guard reached terminal before restarting the same smaller VM profile.

That boot initially had a black display and a SpringBoard wallpaper scene retry
loop. A single guest UI restart recovered lock-screen rendering; a normal swipe
reached Home, after which the companion launched. The current guarded host session
is recorded in `D:\AzeraEmulators\ios-session.json`; no emulator restart was made
just because a health probe timed out. Earlier failed probes remain archived.

New TLS continuation: a separate virtual-phone pairing identity was consented
through its normal Trust prompt. The freshly compiled production C TLS core
completes mutual authentication to that actual VM (`0xc02f`, stage 22, failure 0).
See `ios-pc-tls-validation.json`. Private keys stay under the dedicated D:-backed
lab directory, outside the source workspace and release packages.

The actual ARM DLL now also completes mutual TLS (`0xc02f`, "TLS session open")
against the live iOS VM, with the two guests' clocks coordinated. The unchanged
DLL hash is `19b9a9516deee990caa764d586ece8b08ee159c2339727de63407b393ad86571`.
`ios-arm-tls-validation.json` records the shared lab identity hash, source pins and
real USB transfer boundaries. CE OS APIs and completion scheduling are fixtures;
the iPhone pauses while Unicorn interprets CE instructions. Physical connection
timing and the original-ROM CE runtime remain unverified.

The first full ARM TLS run spent about 134 host seconds interpreting client RSA
signing; the virtual phone replied with `close_notify`. It did not complete TLS.
That failed report is preserved as `ios-arm-tls-before-clock.json`. A subsequent
clock-coordination attempt exposed a QEMU bug: `vusb-pci` treated VM pause as a
guest driver reset and falsely unplugged USB. A private replacement object and
executable now pass the real runtime checks: configuration 1 survives pause,
there is no unplug event, and a queued control transfer completes only on resume.
The same build then passes the complete ARM TLS handshake. No original QEMU file
was modified. The guest resumes when the test exits, including failure paths.

The iOS VM is usable with a smaller, guarded profile. The actual ARM
`AzeraIPhone.dll` now also communicates with that VM's normal iOS USB device:
USBmux v2 negotiation and lockdown `QueryType` pass. The reply's live USB bytes
contain `com.apple.mobile.lockdown`, and the driver reports service confirmed.
This advances the existing direct USB implementation; it does not replace it.

## What ran

- The existing D:-backed RTX/shadow VM, iOS 26.6.2 build 23G90, six virtual CPUs,
  3 GiB configured RAM and a 256 MiB translation cache. The guest reports
  3,186,917,376 physical-memory bytes. Control RPC and Foundation queries pass;
  UIKit and CoreBluetooth classes are loaded. The actual 448 x 932 lock screen
  renders. Numeric Bluetooth authorization is 0; no scan/pairing is proven.
- The first cache-managed run remained live for at least 8 minutes 53 seconds,
  with Windows still reporting 8.3 GiB free at that observation. It was then
  deliberately shut down through the guest API; the original guard observed the
  owned host exit and cleaned up. The USB-enabled run reuses the same budgets.
- The VM's device-side USB is now exposed through a private local QEMU chardev.
  The original research launchers are unchanged; derived copies add the socket.
  The actual guest enumerates as `05ac:12a8`, configuration 1, USBmux interface
  `FF/FE/02`, OUT 01 / IN 81, with 512-byte bulk endpoints. Its other interfaces
  include virtual network functions. Guest `en0` has a virtual IPv4 address;
  internet access has not been tested.
- `test-ios-arm-usb.py` executes the existing ARM DLL in Unicorn, supplying the
  CE USB/OS function table and completion boundary. Every descriptor, control
  and bulk request is forwarded to the real running iOS USB controller. The
  peer implements no USBmux or lockdown responder. The host fixture performs
  ordinary enumeration/address/configuration before attaching the driver.

## Memory problem and correction

The 3 GiB/256 MiB profile alone still hit the existing two-sample, 5 GiB-free
Windows RAM guard. One early trial also included an overly broad source search
that read build artifacts; its memory result is confounded. A later trial without
that scan still filled clean Linux file caches during guest disk reads.

The VM's APFS image lives inside btrfs mounted from another image file. Both disk
layers can populate Linux file cache. `ios-cache-advisor.py` issues best-effort
`POSIX_FADV_DONTNEED` only for those two disk files every ten seconds. Dirty and
mapped pages retain their normal Linux ownership. It does not write the images,
flush them, discard guest RAM, use global `drop_caches`, or modify the existing
cgroup or Windows guard. Samples under `D:\AzeraEmulators\ios-cache` record its
exact PID/start-tick ownership and per-process memory. This solved the observed
host-pressure failure in the preserved runtime trial; it is not an iOS UI/FPS
optimization or a guarantee for arbitrary workloads.

## iPhone source improvements

`AzeraBridgeWire.swift` now owns the Foundation-only encoder and reply assembler
used by the actual SwiftUI/CoreBluetooth app. The app resets the assembler on
session changes. Exact retries cannot redeliver messages; changed same-sequence
frames, gaps/reordering, overflow, invalid CRC/padding and invalid UTF-8 fail.

The compiled Swift sender still passes 64 KiB, empty, corrupted-data and duplicate
ACK tests against the C receiver. New 4 KiB and empty cases execute its real
20-byte framing in both directions, including sequence wrap and duplicate reply
frames. A separate vector suite covers the framing/assembly boundaries. These
are Linux Foundation tests, not an installed iOS app or actual Bluetooth test.

The full SwiftUI/CoreBluetooth app remains unbuilt: this environment has no Apple
iOS SDK. The emulator's development docs describe building with xtool and the SDK
from an Xcode `.xip`; a local archive path was requested asynchronously. Existing
SDK-independent work continues. No Apple Account or authentication-service
changes were made.

## Evidence and next work

- `ios-runtime-checkpoint.json`: guest screen/network/framework capability RPC.
- `ios-usb-validation.json`: actual guest USB descriptors and launcher/source pins.
- `ios-arm-usb-validation.json`: actual ARM DLL hash, complete real USB exchange
  trace and service-confirmed result. The failed first assertion expected the
  service type as UI text; the driver's actual text is "iPhone service confirmed
  over USB". The corrected check additionally requires the live reply bytes.
- `D:\AzeraEmulators\swift-tests\interop.json`: sender/wire/producer/harness pins.
- `checkpoint-validation.json`: current headunit, Android and sender proof audit.

Still required: original-ROM CE driver integration with this VM, the installed
iPhone companion and
actual app exchange, disconnect/cancellation scenarios and physical acceptance.
Do not reuse the physical iPhone's private pairing identity for this virtual
device. Full factory replacement, Wi-Fi services, release packaging and physical
car tests remain unfinished.

Run `Start-iOS.ps1 -Usb` only when no VM is already live. Revalidate the actual
QEMU process and owned guard/launcher before starting anything new. A timeout
in a guest probe does not mean the VM has stopped. Current session/socket paths
are recorded on D:, and a new socket is created for each USB-enabled launch.

The pairing transport controller uses one explicitly owned loopback USB/IP port
and a separate usbmuxd socket/configuration directory. It does not stop or replace
global services. Libusbmuxd clients are directed to that socket with
`USBMUXD_SOCKET_ADDRESS=UNIX:<path>` as supported by
[the primary libusbmuxd implementation](https://github.com/libimobiledevice/libusbmuxd/blob/master/src/libusbmuxd.c).
Keep the virtual exporter's idle IN URB lifetime at the research lab's 1800s;
its default 30s otherwise removes an idle phone from usbmuxd. This does not alter
production CE receive deadlines. Build the private emulator while the VM is
stopped: the observed linker peak was about 2.8 GiB, enough to trigger the host
guard during a live build.

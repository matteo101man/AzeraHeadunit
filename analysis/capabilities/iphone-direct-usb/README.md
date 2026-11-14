# Direct iPhone USB driver investigation

**Implementation update:** A separate [direct USB laboratory implementation](../../../iphone-usb/README.md) now builds an ARM CE driver, diagnostic and registration/removal utility. It includes descriptor collection, an app-free usbmux version test, and a bounded companion ping/reply attempt. Its simulated ARM/protocol tests pass. Physical compatibility, the Swift app and any required host pairing remain unverified. The research status at the bottom predates that implementation.

Owner configuration: iPhone 13, **iOS 18.7.8**, existing plain USB-A/Lightning cable, 2013 Azera original CE head unit. A real connection returned “USB not recognized.” The owner prefers software/custom-driver work without buying a board or another cable.

## Finding

**A direct software-only link is technically plausible and has a concrete protocol candidate: Apple's USB multiplexing transport, implemented by usbmuxd. It is not yet demonstrated on this head unit or this phone.** The external ESP32 architecture is not a prerequisite for investigating this path.

The proposed connection is:

`Azera Homebrew ⇄ CE USB client + usbmux transport ⇄ existing USB cable ⇄ foreground iPhone companion app`

The phone app would run a local TCP listener. A CE implementation would connect to that phone port through USB multiplexing; application messages could then carry text cards and request/reply records. The phone app would obtain weather/calendar/destination data through its own permitted APIs. Merely loading a driver would not enable those features.

The upstream [usbmuxd README](https://github.com/libimobiledevice/usbmuxd) explicitly describes connections to listening localhost sockets on iOS devices. [libusbmuxd](https://github.com/libimobiledevice/libusbmuxd) supplies `iproxy` for port forwarding but requires a usbmux daemon underneath. Therefore compiling the desktop client library for ARM alone would not supply CE USB support. The existing upstream implementations do not establish Windows CE support, App Store acceptance, or compatibility with the owner's exact iOS build.

## Evidence in the Azera image

`analysis/platform-registry-readable.txt`, lines 32–39, identifies the USB host driver as `musbhcd.dll`; line 553 shows active `HCD1:`. Lines 820–822 register generic HID and mass-storage clients. The recovered registry does not show an Apple/usbmux client. This supports investigating a missing client, but **does not prove where the physical connection failed**. The console USB port's route to this CE host must also be established on the actual car; an OEM controller could mediate a port even when CE has an active host.

The original `usbd.dll` function table at `C06360D0` is 172 bytes. `ce-api-evidence.json` records original addresses and confirms they point inside executable sections. Relevant functions include GetDeviceInfo, GetDescriptor, OpenPipe, IssueBulkTransfer, transfer status, cancellation and cleanup. [Microsoft's USB_FUNCS definition](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms923262(v=msdn.10)) supports the index mapping.

These are the necessary transport primitives, not proof that an iPhone transfer will succeed. There is no direct SetConfiguration entry in this published client function table. That matters because the Apple interface may be in a configuration CE has not activated. Sending an arbitrary SET_CONFIGURATION request could leave CE's cached interface/pipe state inconsistent; configuration changes need a supported, verified CE path rather than a blind control request.

The earlier ESP32 driver uses a different lab identity and protocol. Its ARM build machinery and cancellation approach are useful starting points; its request codes and device binding cannot communicate with an iPhone.

## USB and protocol map recovered from upstream code

Primary source snapshots are pinned in `sources.json` with commit hashes and SHA256 hashes. Downloaded sources retain their upstream copyright/license headers and are research material, not a distributed CE port. Local code in `decode.py` decodes descriptor and packet layout facts independently.

| Layer | Concrete target | Evidence/limit |
|---|---|---|
| Enumeration | Apple VID `05AC`; actual phone PID/configurations must be collected | No actual Azera USB descriptors are available |
| Interface | Class `FF`, subclass `FE`, protocol `02`, bulk IN and OUT | `usbmuxd-usb.h`; inspect all configuration values/alternate settings, not a hardcoded endpoint number |
| Host binding | Matching CE USB client DLL | Need exact observed identity; no broad Apple/class catch-all registration |
| USB IO | Bulk pipes with completion/cancellation, fragmentation and packet termination | `usbmuxd-usb.c` includes zero-length termination for packet-size multiples |
| Mux negotiation | Initial 8-byte mux header plus 12-byte version body; version 2 offer | `usbmuxd-device.c`; not a desktop daemon plist packet |
| Mux v2 | 16-byte header, magic `FEEDFACE`, TX/RX sequence, setup payload `07` | Negotiated only after valid version response |
| Logical connection | TCP-shaped SYN/SYN-ACK/ACK, sequence/ACK/window, teardown | Requires a real state machine; raw text sent to bulk OUT is insufficient |
| Host trust | Investigate normal lockdown pairing, certificates and pair-record persistence | Upstream preflight handles trust. Do not assume a custom socket always requires the full service stack, or that trust can be skipped on iOS 18.7.8 |
| Application | Foreground phone listener, bounded messages and explicit replies | Must be tested with a signed app on the real iPhone |

Initial host hello, generated offline:

```text
00 00 00 00  00 00 00 14  00 00 00 02  00 00 00 00  00 00 00 00
protocol=0  total=20       major=2       minor=0      padding=0
```

This is **a test vector, not a capture**. Numbers are big-endian. The local decoder also recognizes v2 headers and TCP-shaped fields. It checks lengths, descriptor boundaries, exact interface tuple and bulk endpoint types. The upstream config search currently uses an OR condition for interface fields; our diagnostic's candidate classification intentionally requires the full tuple and both bulk directions to avoid labeling unrelated vendor interfaces as confirmed mux.

Run from the repository root:

```powershell
python analysis/capabilities/iphone-direct-usb/decode.py test
python analysis/capabilities/iphone-direct-usb/decode.py config captured-configuration.bin
python analysis/capabilities/iphone-direct-usb/decode.py mux captured-packet.bin --version 2
```

`decoder-test-results.json` records passing synthetic tests for swapped endpoints, wrong interface/type, malformed/truncated descriptors, initial version offer, setup, TCP header and invalid mux frames. No traffic was transmitted to a phone or head unit.

## What “custom driver” would mean here

1. **A CE USB client:** matched to the observed phone/interface; reads descriptors and opens only the intended bulk pipes. Reports enumeration, selected configuration and endpoints. The first version should stop at descriptor collection.
2. **A CE usbmux transport:** version/setup exchange followed by one logical connection. Adapt the USB backend and required threading/time/socket facilities to CE; retain upstream licensing if porting implementation code. A desktop `.sys` or `.inf` is not a CE ARM solution.
3. **An iPhone app:** a foreground local listener that replies to a nonce-bearing ping, then exchanges bounded data. It uses ordinary networking API calls; the host supplies the USB tunnel. It still requires a signed iOS build. Loopback binding and reachability through usbmux must be proved rather than assumed.

The original factory iPod/ExternalAccessory route is separate. Apple's [External Accessory guide](https://developer.apple.com/library/archive/featuredarticles/ExternalAccessoryPT/Introduction/Introduction.html) describes supported accessory protocols for MFi accessories. A CE registry entry alone cannot create that Apple accessory protocol. The usbmux candidate treats CE as a computer host instead.

An Apple USB Ethernet/hotspot driver based on [Linux ipheth](https://github.com/torvalds/linux/blob/master/drivers/net/usb/ipheth.c) is another direct-cable possibility. It adds network-driver/NDIS integration, configuration, IP addressing and tethering behavior; it is a larger first target than one mux request/reply. Hotspot data and usbmux data use separate interfaces.

## Evidence milestones with existing hardware

- **PC baseline:** With the existing cable, unlock the iPhone and connect it to the Windows PC. `Collect-IPhoneUsb.ps1` reads PnP identity/interface/service information without changing drivers. It omits serials. A positive result establishes the observed identity and cable data operation on the PC; it does not prove the Azera port works. No PC inventory has been run in this investigation.
- **Car enumeration:** A descriptor-only CE client/collector must establish whether this port exposes Apple descriptors to CE, which configuration CE selected, and whether the mux interface is available. “USB not recognized” alone cannot answer these questions. If descriptors never reach CE, changing a client binding alone will not solve it.
- **Mux handshake:** Open the observed pipes, send the standard version offer, receive a valid version response, then negotiate setup. Record detach and timeout behavior. No pairing or media-service work is needed to claim this smaller milestone.
- **Companion link:** Prove the phone's listener with a standard computer host, then the CE transport, using a matching nonce reply. This isolates app/iOS behavior from CE porting failures. Use normal owner-approved trust prompts if required. No jailbreak, certificate bypass or lock-state bypass is part of this design.
- **Features afterward:** Add text cards, calendar/weather payloads and explicit commands only once delivery, reconnect and foreground/lock behavior are established.

[Apple's accessory guidance](https://support.apple.com/en-us/111806) explains that locked-device access can affect USB connections. Test unlocked/foreground first. The owner reports iOS 18.7.8; Apple lists that build and iPhone 13 support in its [release information](https://support.apple.com/en-me/127003), but that is not a usbmux compatibility certification. No downgrade or phone setting change is prescribed here.

**Current status:** Direct software architecture identified; firmware primitives and protocol layouts checked; offline decoder/tests completed. No direct iPhone CE driver has been built, registered or installed, and no physical compatibility claim is made. The next implementation target is a narrowly matched descriptor collector, followed by a version-handshake prototype.

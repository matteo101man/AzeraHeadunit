# Building the existing iPhone companion in WSL

This SwiftPM target uses the same three Swift source files as `project.yml`.
It has no package dependencies, keeps the iOS 16 minimum and Swift 5 language
mode, and declares the Bluetooth purpose string in `Info.plist`.

The task's verified xtool 1.24.0 is installed at
`/opt/vphone/azera-ios-tools/1.24.0/xtool`. Its official release SHA-256 is recorded
under `D:\AzeraEmulators\ios-tools`. No Apple credentials were given to xtool.

Apple's Xcode 27.1 archive has now been downloaded through the authenticated
official page to `D:\AzeraEmulators\ios-tools\Xcode_27.1.xip`. Its 2,027,369,056
bytes, SHA-256 and XAR magic are recorded in `xcode-download.json` there. The
archive's signature has not been independently verified. The SDK installation
completed successfully and `xtool sdk status` reports the normal Darwin bundle
at `/root/.swiftpm/swift-sdks/darwin.artifactbundle`.

The installation command was:

```sh
/opt/vphone/azera-ios-tools/1.24.0/xtool sdk install /mnt/d/AzeraEmulators/ios-tools/Xcode_27.1.xip
```

Run SDK extraction and the first full compile with the iOS VM stopped. The
existing Windows RAM guard remains required when restarting the VM.

Then, from this directory in WSL:

```sh
/opt/vphone/azera-ios-tools/1.24.0/xtool dev build --configuration release --ipa
```

The VM's existing `install-ipa.py` tool can install/sign the resulting IPA inside
the virtual phone. Physical iPhone signing and provisioning are separate work.
Do not run `xtool setup`, create an Apple credential, or change account services
as part of SDK installation. Building an unsigned IPA uses `sdk install` and
`dev build`; the existing VM handles its own lab signing.

The full UIKit/CoreBluetooth build completed and produced
`xtool/AzeraBridgeLab.ipa` (minimum iOS 16). `build-validation.json` pins the IPA
and all three Swift sources. Building, installing and launching are separate
evidence fields; compilation alone does not prove BLE or headunit integration.

Primary references:
[official xtool installation](https://xtool.sh/documentation/xtool/installation-linux/)
and [app configuration](https://github.com/xtool-org/xtool/blob/main/Documentation/xtool.docc/Control.md).

# Azera USB companion for Expo / EAS

This project adds a native iOS loopback TCP listener to an Expo app. Expo Go can preview the interface, but cannot run this listener. The EAS `preview` profile creates an internally distributed app with JavaScript bundled into it, so the car test needs neither Metro nor the Windows PC.

The project is linked to [the Azera EAS project](https://expo.dev/accounts/gmarketai/projects/azera-usb-companion). A physical iPhone build needs Apple Developer signing credentials and the phone registered in the provisioning profile. Enter Apple authentication only in EAS's interactive flow, never in a chat message.

From PowerShell in this folder:

```powershell
./Build-iPhone.ps1 -RegisterDevice
./Build-iPhone.ps1
```

The first command supplies the EAS device-registration instructions. Open its registration link on the iPhone 13. The second starts the cloud build and handles Apple team selection and signing. If the device is already registered on the selected team, registration can be skipped. Install the resulting app using the EAS installation link. This is a device build; a simulator build cannot run on the phone.

Keep the installed app open, enter a short reply, and tap **Start USB listener**. Wait for **Listening**, then connect the unlocked phone to the car with the existing cable. The head-unit diagnostic in mode 2 sends a nonce-bearing AZP1 ping to phone port 32413. A matching reply appears on the Hyundai screen. The app's “reply sent” counter alone is not proof of host receipt.

The native listener binds only to `127.0.0.1`, accepts one connection at a time, limits a ping to 12 bytes and a reply to 192 UTF-8 bytes, and closes stalled connections after 15 seconds. It stops on entering the background. It does not request a pairing record, access calendar data, or implement mirroring. USB delivery on iOS 18.7.8 still needs the actual app test.

`modules/azera-usb/ios/UsbLabServer.swift` adapts the standalone `../AzeraUsbLab.swift` transport to Expo events. Update both transport implementations together if changing the wire protocol. EAS discovers the local module through `expo.autolinking.nativeModulesDir`.

Checked locally: TypeScript, Expo iOS production JavaScript export, and Apple native-module discovery. Native Swift compilation and a signed IPA require the cloud build; JavaScript export does not prove either.

References: [Expo native modules](https://docs.expo.dev/modules/module-api/), [EAS iPhone device builds](https://docs.expo.dev/tutorial/eas/ios-development-build-for-devices/).

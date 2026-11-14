# Current storage and icon checkpoint

The current standalone app is 610,304 bytes, 104 original-ROM-verified imports,
SHA-256 `ee47335cd3869316bcb53db9e248f5c4ff5fe33d901f635e4dc53be195d8c1df`.
Normal startup MIM transport and factory takeover remain disabled.

The user asked for generated icons rather than text actions, animated error /
unavailable / disconnected statuses, and then asked that the artwork blend
with the existing K.K. Bossa home page. The first glossy glass set is retained
as `assets/aero-v1`; the integrated `assets/aero-v2` uses softer cel shading,
blue outlines, muted mint and warm ivory. Enlarged navigation icons AlphaBlend
over puffy button shading. Short bounce behavior is preserved. Main hubs/footer
and common actions use icons; actual data labels and keyboard characters remain.
Status badges animate and open exact diagnostic details on tap. Further legacy
control coverage and consistency review remain in the accepted work list.

The browser retains 64 entries at a time and reaches later batches with Next,
earlier batches with Previous and the first batch with Refresh. ARM checks
reach 1,025 files. Original-ROM tests independently enumerate 150 files, visit
all three batches, preview exact bytes, distinguish empty folders, remove and
recover from an unavailable directory, show status details and join on close.
Physical SSD/USB and media playback acceptance are unfinished.

All affected ARM suites, original-ROM radio / sound / storage / network / Wi-Fi /
main regression / inbox, and coupled Android BLE-to-CE transfer pass for this
app. Radio testing now waits for actual rendered band/frequency after readback,
instead of immediately beginning another request while the UI shows pending.
The four rendered radio states are verified separately from exact wire packets.
The trial one-ms read wait was removed; no runtime mutex policy was changed.

`verify-file-transfer-checkpoint.py` passes, including the new
`verify-storage-aero.py`. Current native previews are in `integration-lab/storage-ui/`;
the saved review has source-frame and proof hashes. The lab bundle is
`phone-bridge/network/dist/packages/1794628517008652200/AzeraHeadunit-network-lab.zip`,
6,421,771 bytes, SHA-256
`69f7cf454c556c523b235c49d4bb6e4698f27c4a4b2bff6919c846a6c354733b`.
ZIP contents were read back and checked. It includes source artwork and prompts.

Next implementation requirements are recorded in `UI-CARPLAY-MIC-WORK.md`:
native wired CarPlay porting/testing (explicitly confirmed by the user), and
microphone sensitivity with a real live level meter and car/Android/iPhone source
selection. Public LIVI source was downloaded and pinned for port research, but
no CarPlay receiver has yet been ported or established a session. Existing
fixed-buffer CE input capture is a starting point for microphone integration;
neither the new microphone settings page nor phone audio streaming is implemented.
No source, ROM or existing package was installed or flashed to the car.

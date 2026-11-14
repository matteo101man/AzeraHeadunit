AZERA CAR CAPTURE v2 — nine remaining GMarket checks
===================================================

The October 13 review removed repeat factory baseline, contacts collection,
climate, XM, clock, optional CD/AUX/iPod, voice and other broad survey steps.
No radio-preset or Bluetooth-song-metadata steps remain. Done records your
observation; tap Problem when audio, camera, controls or restoration fail.

IMPORTANT: USB interferes with Bluetooth music on this car. Use the internal
recorder for the next focused session, with the flash drive REMOVED throughout.

INTERNAL RECORDER — one-time Explorer copy
1. While parked, use GMarket's CE Desktop button with factory programs running.
2. Create My Device > DiskA3 > GMarketCapture if it does not exist.
3. COPY DiskB > AzeraCarCapture > InternalRecorder > AzeraCarCapture.exe
   into DiskA3 > GMarketCapture. Do not copy the entire results folder internally.
4. Run that INTERNAL AzeraCarCapture.exe. Unplug the flash drive BEFORE Start.
   The tool refuses Start if DiskB is still mounted. Needs 48 MB confirmed free.
5. Tap Start capture. After the snapshot, return to the car screen using the
   desktop helper's Return to Hyundai button; the instruction bar stays visible.
   Tap Move bar if it covers a control you need.
6. Follow the nine checks. Skip checks you cannot perform. Never make emergency,
   SOS, Assist or Blue Link calls. Reverse only while parked, foot on the brake.
7. Tap Finish or complete the last step. KEEP USB OUT until Capture complete.
8. Close, reinsert USB, open CE Desktop, then COPY (not move) this folder:
   DiskA3 > GMarketCapture > Azera-capture-results
   to DiskB. Bring the complete folder back to the PC.

Results are unique RunNNNNNNNN folders; old internal results are retained.
Do not run two recorders concurrently. The internal recorder never copies
its own GMarketCapture directory into snapshots. Before each file it preserves
8 MB internal free space for logs/reporting; failed/skipped copies are reported.
It makes no startup/registry changes and does not claim to fix USB interference.

NINE CHECKS
Setup; GMarket camera handoff; GMarket recent calls; connected-call keypad/mute/
transfer; incoming-call handoff; Bluetooth without USB; radio feedback without
presets; sound/illumination; Finish. Already verified GMarket checks can be skipped.

USB RECORDER
The top-level AzeraCarCapture.exe is still available for USB-only collection.
Keep USB plugged in throughout that run. Skip Bluetooth speaker testing there.
Start + media remains optional: failed LibComm discovery is reported, and the
guarded logger never writes memory without validating its original object/table.

MEDIA-SAFE SNAPSHOTS
Every copied file gets .azcap appended, e.g. PhotoAlbum.jpg.azcap. Its bytes are
unchanged, but Hyundai's extension-based scanner cannot select it as JPG/MP3.
The report records original source and saved destination. Existing old captures
may still contain playable images; the tool does not rename or delete evidence.

PC IMPORT (original filenames restored only on PC)
python usb-car-capture/decode-results.py E:/Azera-capture-results
This creates a verified evidence folder under analysis/device-results. Do not
strip .azcap on the flash drive or copy decoded results back to the car.

System/Bluetooth logging is turned off at Finish; failures are explicitly
reported. A normal restart resets the transient factory logging switches.
Physical USB-free recorder behavior and new GMarket controls need the parked
check; ARM fixtures and original-ROM emulator checks are offline evidence.

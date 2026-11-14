# Car mirror run 4: lockdown connect stalled (2026-10-12)

The drive capture has one attempt. Configuration 3 was active, mux was offered on 3/4, and no capture interface was offered. GET_MODE completed with 4:4:3:4. Both identity files loaded; neither HostID acceptance nor TLS was tested.

The version-2 hello received 20 bytes immediately. Setup and the 36-byte SYN to port 62078 completed. The subsequent 512-byte IN read took 5451 ms, reported zero bytes, and cancellation remained incomplete (0x2001). Borrowed trust code 2 / detail 1 identifies connect failure before QueryType and StartSession. The legacy SET_MODE record is a placeholder: control_in refused submission because the transfer was already abandoned. Fault 0x2123 therefore did not show a rejected mode request. The second callback was rejected with reason 6 / detail 1. No video arrived.

## Correction staged for the next car test

- Before the connection is established, request the base SYN response size: 36 bytes for mux v2, 28 for v1. Fragmented responses accumulate; once a length is available, remaining bytes are bounded to that packet and the receive buffer. Connected traffic continues using the endpoint packet size. This isolates the exact-read versus oversized-read behavior; it does not prove the original read's underlying hardware cause.
- If trust leaves an abandoned transfer or a detached device, skip SET_MODE and record event 12 (enable_not_submitted), fault 0x212b. The screen names usbmux connect failure before login.
- After detach and worker exit, a new attach uses the old API table to check and close a retained transfer. Only after successful completion, transfer closure, and pipe closure may the buffers and API table be reused. A still-incomplete transfer remains retained and reconnect is rejected; reboot is still required if the controller never releases it.

The setup/SYN wire format was checked against upstream usbmuxd src/device.c:
https://github.com/libimobiledevice/usbmuxd/blob/master/src/device.c

Actual ARM simulations passed: 37 transport cases, 15 mirror cases, 36 UI cases, 15 mirror UI cases. New cases cover exact SYN read sizing, stuck cancellation with no SET_MODE submission, retained ownership after detach, and recovery after late completion. These are simulated CE/USB calls; the changed driver has not yet been tested in the car.

## Next run

Disconnect the phone and reboot the head unit before replacing the pinned DLL. Copy the three binaries from E:\IPhoneLab into \DiskA3\IPhoneLab, keeping the existing .pid/.mode/.host/.pair files (mode 4). Open the internal diagnostic, connect the unlocked phone, and wait for the terminal result. Return the flash drive and allow report export. The first post-SYN IN operation should request 36 bytes; if it completes, the next evidence is QueryType, StartSession, then TLS. If the driver reports a stuck cancellation again, save reports before rebooting.

The original capture and original three binaries are preserved here. Pairing files are not copied into this evidence folder. The flash drive's returned reports remain in place.

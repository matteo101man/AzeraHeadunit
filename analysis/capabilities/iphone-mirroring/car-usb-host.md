# The car's USB host (musbhcd.dll): how bulk IN transfers end

2026-11-21. Source: the decompiled corpus in `analysis/carplay-research/ce-musbhcd/corpus/musbhcd.dll`
plus instruction-level reads of `analysis/firmware/os-extracted/fs/Windows/musbhcd.dll` and `usbmsc.dll`.
The findings match every bulk IN logged by the car (`iphone-usb/evidence/*`, `analysis/car-logs/2026-11-21b`).

## Rules

TD fields: +0x10 physical buffer, +0x14 virtual buffer, +0x18 total, +0x1c done, +0x20 this packet's bytes.

1. **A transfer ends only when exactly the requested bytes have arrived.**
   - `c08c9a34` (IN packet / DMA done) adds the packet's bytes to `done` and re-arms ReqPkt while `done < total`.
   - It never compares against wMaxPacketSize, so a short packet does not end the transfer.
   - `USB_SHORT_TRANSFER_OK` (0x200) is never read. No underrun error is produced.
2. **A packet bigger than the space left hangs the transfer.**
   - In ReadDMA `c08c653c`, when RxCount > L it returns 0x104, and the caller ignores it (`c08c9bc8`).
   - RxPktRdy stays set and no further interrupt comes.
3. **The pending byte count is invisible.**
   - GetTransferStatus reports 0 bytes until completion.
   - `*lpdwBytesTransferred` is written only in DoneTransfer `c08c930c`.
4. **AbortTransfer flushes the FIFO and clears the host's data toggle.**
   - `c08c96a0` does `RxCSR |= 0x90`: FlushFIFO plus ClrDataTog.
   - The phone keeps its own toggle, so its next packet can be ACKed and silently dropped as a duplicate.
   - This is the likely cause of the 950 = 512 + 438 DevicePublicKey reply arriving as only 438 bytes (2.0.16 car run).
   - The bytes that arrived before the abort are kept and reported. The offset advances per packet, so several short packets can sit back to back.
5. **DMA path.**
   - DMA is on (registry `Dma`=1).
   - With physAddr 0, `c08c887c` uses a bounce buffer from a 128 KB pool. `c08c930c` copies it to the client buffer at completion.
   - Multiples of 512 use a remain-8 trick (DMA of R-8, then 8 bytes). This is the path `usbmsc.dll` uses for 512·n sector reads.
6. **How the car's mass storage driver reads (`usbmsc.dll`).**
   - Every request has an exact, known length: CSW 13 bytes, data min(remaining, 16 KB).
   - It uses AllocPhysMem buffers (physAddr ≠ 0) and callbacks.
   - It never relies on a short packet.

## What the iPhone driver does since 2.0.18 (`iphone-usb/ce/driver.c`)

- **Capture frame reads:**
  - At a frame start, read one packet (512). A frame of 512 bytes or more completes it; a smaller message is cancelled after 60 ms.
  - Once the frame length is known, read the rest exactly: whole packets in one request of at most 16 KB, then the short tail as one exact request.
- **After every cancelled IN read (capture and usbmux):** send CLEAR_FEATURE(ENDPOINT_HALT) to the IN endpoint (`rx_toggle_resync`), so the phone's toggle restarts at DATA0 too.
- **Lost or garbled data while streaming:** the capture skips to the next plausible frame header (`qt_resync`, event `qt_resync` in the mirror file) instead of ending the session.

## Not established

- **Short final packet after a multi-packet DMA.** One exact request with R > 512 and R % 512 ≠ 0 (DMAReqMode 0 ending in a short packet) is never used by usbmsc. The driver avoids it by splitting off the tail.
- **Zero-length packets.** If the phone ends a 512·n-byte frame with one, the next read waits for its timeout and is then cancelled and cleared like any other.
- **Clear halt mid-stream.** That the iPhone honours CLEAR_FEATURE(HALT) on its bulk IN mid-stream (USB spec: it must reset the toggle).
- **Messages split across transfers.** That the phone sends each capture message as its own USB transfer. If it coalesces two messages, an exact tail read can be smaller than the arriving packet and hang until cancel. The data is then lost and resync recovers.
- **Stuck aborts.** Why some older aborts never completed (observation in car-tls-header-detach). The only defect found is `c08c96a0` returning without LeaveCriticalSection when the pipe or OTG pointer is NULL.

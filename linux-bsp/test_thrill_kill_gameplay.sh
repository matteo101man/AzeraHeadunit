#!/usr/bin/env bash
set -euo pipefail

WORK=/root/azera-psx-test
IMG="$WORK/azera-usb-ps1.ext4"
LOG="$WORK/thrill-kill-arena.log"
ZIMAGE=/mnt/d/AzeraHeadunit/linux-bsp/dist/zImage

{
    sleep 4
    echo "mount /dev/vda /mnt/usb"
    echo "/mnt/usb/PS1/azera-psx --headless --autopress --bios /mnt/usb/PS1 --game /mnt/usb/PS1/THRILL_KILL.CUE --frames 5500 --snap 4900:/mnt/usb/snap-10-arena1.ppm --snap 5250:/mnt/usb/snap-11-arena2.ppm --snap 5480:/mnt/usb/snap-12-arena3.ppm"
    echo "free -m"
    echo "sync && umount /mnt/usb && echo AZERA_TK_ARENA_DONE"
    sleep 200
} | timeout 240 qemu-system-arm \
    -M virt -cpu cortex-a7 -m 256 -nographic \
    -kernel "$ZIMAGE" \
    -append "console=ttyAMA0 earlycon=pl011,0x09000000 rdinit=/init" \
    -drive "file=$IMG,if=none,format=raw,id=hd0" \
    -device virtio-blk-device,drive=hd0 \
    > "$LOG" 2>&1 || true

tail -n 30 "$LOG"

for name in snap-10-arena1.ppm snap-11-arena2.ppm snap-12-arena3.ppm; do
    debugfs -R "dump /$name $WORK/snaps/$name" "$IMG" >/dev/null 2>&1 || true
done

python3 - << 'PYEOF'
import os, struct, zlib

def write_png(path, w, h, rgb):
    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
    raw = bytearray()
    for y in range(h):
        raw.append(0)
        raw.extend(rgb[y * w * 3 : (y + 1) * w * 3])
    png = (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(bytes(raw), 9))
        + chunk(b"IEND", b"")
    )
    with open(path, "wb") as f:
        f.write(png)

for name in ["snap-10-arena1.ppm", "snap-11-arena2.ppm", "snap-12-arena3.ppm"]:
    p = os.path.join("/root/azera-psx-test/snaps", name)
    if os.path.exists(p) and os.path.getsize(p) > 100000:
        data = open(p, "rb").read()
        hdr = data.index(b"255\n") + 4
        out = os.path.join("/mnt/d/AzeraHeadunit/linux-bsp/dist/thrill-kill-proof", name.replace(".ppm", ".png"))
        write_png(out, 800, 480, data[hdr : hdr + 800 * 480 * 3])
        print(f"Saved {out} ({os.path.getsize(out)} bytes)")
PYEOF

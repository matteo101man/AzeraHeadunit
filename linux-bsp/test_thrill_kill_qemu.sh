#!/usr/bin/env bash
set -euo pipefail

WORK=/root/azera-psx-test
IMG="$WORK/azera-usb-ps1.ext4"
LOG="$WORK/thrill-kill-qemu.log"
ZIMAGE=/mnt/d/AzeraHeadunit/linux-bsp/dist/zImage
PSX_BIN=/mnt/d/AzeraHeadunit/linux-bsp/dist/azera-psx
BIOS_SRC="/mnt/c/Users/Matteo/Downloads/Thrill Kill Src/SCPH1001.BIN"
DISC_DIR="/mnt/c/Users/Matteo/Downloads/GDecomp/quickextracts/Thrill Kill (U) [SLUS-00752]"

mkdir -p "$WORK/usb-stage/PS1" "$WORK/snaps"

echo "=== [1/3] Staging Virtual USB Stick (ext4) with Thrill Kill (SLUS-00752) + SCPH1001.BIN + azera-psx ==="
cp "$PSX_BIN" "$WORK/usb-stage/PS1/azera-psx"
chmod 0755 "$WORK/usb-stage/PS1/azera-psx"
cp "$BIOS_SRC" "$WORK/usb-stage/PS1/SCPH1001.BIN"
ln -sf SCPH1001.BIN "$WORK/usb-stage/PS1/scph1001.bin"
cp "$DISC_DIR/THRILL_KILL.CUE" "$WORK/usb-stage/PS1/THRILL_KILL.CUE"
if [ ! -f "$WORK/usb-stage/PS1/THRILL_KILL.BIN" ]; then
    cp "$DISC_DIR/THRILL_KILL.BIN" "$WORK/usb-stage/PS1/THRILL_KILL.BIN"
fi

# Build ext4 virtual USB disk (720 MiB: holds 626 MiB disc + BIOS + azera-psx + output PPMs)
rm -f "$IMG"
truncate -s 740M "$IMG"
mkfs.ext4 -q -F -d "$WORK/usb-stage" "$IMG"
ls -lh "$IMG"

echo "=== [2/3] Booting REAL Azera Linux 6.6.166 Kernel (256 MiB SDRAM) & Running Thrill Kill ==="
# Drive interactive BusyBox root shell inside QEMU via stdin pipe
{
    sleep 4
    echo "mount /dev/vda /mnt/usb && ls -la /mnt/usb/PS1"
    echo "free -m"
    echo "/mnt/usb/PS1/azera-psx --headless --verbose --autopress --bios /mnt/usb/PS1 --game /mnt/usb/PS1/THRILL_KILL.CUE --frames 1500 --snap 240:/mnt/usb/snap-01-bios.ppm --snap 540:/mnt/usb/snap-02-intro.ppm --snap 950:/mnt/usb/snap-03-title.ppm --snap 1480:/mnt/usb/snap-04-game.ppm"
    echo "free -m"
    echo "sync && umount /mnt/usb && echo AZERA_TK_RUN_DONE"
    sleep 150
} | timeout 180 qemu-system-arm \
    -M virt -cpu cortex-a7 -m 256 -nographic \
    -kernel "$ZIMAGE" \
    -append "console=ttyAMA0 earlycon=pl011,0x09000000 rdinit=/init" \
    -drive "file=$IMG,if=none,format=raw,id=hd0" \
    -device virtio-blk-device,drive=hd0 \
    > "$LOG" 2>&1 || true

echo "=== QEMU Serial Console Output ==="
tail -n 80 "$LOG"

echo "=== [3/3] Extracting Live 800x480 Thrill Kill Screenshots from Virtual USB ==="
mkdir -p "$WORK/mnt"
# Use debugfs (no loop mount needed inside WSL2) to pull out all captured PPMs cleanly!
for name in snap-01-bios.ppm snap-02-intro.ppm snap-03-title.ppm snap-04-game.ppm; do
    debugfs -R "dump /$name $WORK/snaps/$name" "$IMG" >/dev/null 2>&1 || true
done
ls -lh "$WORK/snaps/"

python3 - << 'PYEOF'
import os, struct, zlib

def write_png(path, w, h, rgb):
    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
    raw = bytearray()
    stride = w * 3
    for y in range(h):
        raw.append(0)
        raw.extend(rgb[y * stride : (y + 1) * stride])
    png = (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(bytes(raw), 9))
        + chunk(b"IEND", b"")
    )
    with open(path, "wb") as f:
        f.write(png)

src_dir = "/root/azera-psx-test/snaps"
dst_dir = "/mnt/d/AzeraHeadunit/linux-bsp/dist/thrill-kill-proof"
os.makedirs(dst_dir, exist_ok=True)
for fname in sorted(os.listdir(src_dir)):
    if not fname.endswith(".ppm"):
        continue
    p = os.path.join(src_dir, fname)
    if os.path.getsize(p) < 100000:
        continue
    data = open(p, "rb").read()
    hdr_end = data.index(b"255\n") + 4
    rgb = data[hdr_end : hdr_end + 800 * 480 * 3]
    out = os.path.join(dst_dir, fname.replace(".ppm", ".png"))
    write_png(out, 800, 480, rgb)
    print(f"Saved {out} ({os.path.getsize(out)} bytes)")
PYEOF

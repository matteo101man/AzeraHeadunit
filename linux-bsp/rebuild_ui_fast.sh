#!/usr/bin/env bash
set -euo pipefail

BUILD_ROOT=/root/azera-linux-build
K="$BUILD_ROOT/linux-6.6"
BSP=/mnt/d/AzeraHeadunit/linux-bsp
ROOTFS="$BUILD_ROOT/initramfs-root"
DIST="$BSP/dist"

echo "=== [1/5] Cross-compiling Exact GMarket+Linux UI + Exact WinCE Map + DiskA2 Mount Helper ==="
arm-linux-gnueabihf-gcc -O2 -Wall -Wextra -Werror -mcpu=cortex-a8 -mfpu=neon -ftree-vectorize \
    -c "$BSP/userspace/azera_fb_ui.c" -o "$BUILD_ROOT/userspace-bin/azera_fb_ui.o"
arm-linux-gnueabihf-gcc -O2 -mcpu=cortex-a8 -mfpu=neon -ftree-vectorize \
    -c "$BSP/userspace/azera_gm_map.c" -o "$BUILD_ROOT/userspace-bin/azera_gm_map.o"
arm-linux-gnueabihf-gcc -O2 -static -mcpu=cortex-a8 -mfpu=neon \
    "$BUILD_ROOT/userspace-bin/azera_fb_ui.o" "$BUILD_ROOT/userspace-bin/azera_gm_map.o" -lm \
    -o "$BUILD_ROOT/userspace-bin/azera-fb-ui"
arm-linux-gnueabihf-strip "$BUILD_ROOT/userspace-bin/azera-fb-ui"
arm-linux-gnueabihf-gcc -O2 -Wall -Wextra -Werror -static -mcpu=cortex-a8 -mfpu=neon \
    "$BSP/userspace/azera_mount_internal.c" -o "$BUILD_ROOT/userspace-bin/azera-mount-internal"
arm-linux-gnueabihf-strip "$BUILD_ROOT/userspace-bin/azera-mount-internal"
ls -lh "$BUILD_ROOT/userspace-bin/azera-fb-ui" "$BUILD_ROOT/userspace-bin/azera-mount-internal"

echo "=== [2/5] Updating Initramfs ==="
cp "$BUILD_ROOT/userspace-bin/azera-fb-ui" "$ROOTFS/usr/bin/azera-fb-ui"
cp "$BUILD_ROOT/userspace-bin/azera-mount-internal" "$ROOTFS/usr/bin/azera-mount-internal"
chmod 0755 "$ROOTFS/usr/bin/azera-fb-ui" "$ROOTFS/usr/bin/azera-mount-internal"
tr -d '\r' < "$BSP/userspace/init" > "$ROOTFS/init"
chmod 0755 "$ROOTFS/init"
(cd "$ROOTFS" && find . -print0 | cpio --null -ov --format=newc --owner=0:0 > "$BUILD_ROOT/azera-initramfs.cpio" 2>/dev/null)
gzip -9 -c "$BUILD_ROOT/azera-initramfs.cpio" > "$BUILD_ROOT/azera-initramfs.cpio.gz"
ls -lh "$BUILD_ROOT/azera-initramfs.cpio" "$BUILD_ROOT/azera-initramfs.cpio.gz"

echo "=== [3/5] Syncing Azera Drivers & Building Linux 6.6 zImage ==="
cp "$BSP/drivers/azera_micom.c" "$K/drivers/misc/azera/azera_micom.c"
cd "$K"
scripts/config \
    --enable CONFIG_SCSI \
    --enable CONFIG_BLK_DEV_SD \
    --enable CONFIG_USB_STORAGE \
    --enable CONFIG_EXFAT_FS \
    --enable CONFIG_HID \
    --enable CONFIG_HID_GENERIC \
    --enable CONFIG_USB_HID \
    --enable CONFIG_INPUT_JOYDEV \
    --enable CONFIG_USB_NET_DRIVERS \
    --enable CONFIG_USB_USBNET \
    --enable CONFIG_USB_NET_CDCETHER \
    --enable CONFIG_USB_NET_RNDIS_HOST \
    --enable CONFIG_SND_PCM_OSS \
    --enable CONFIG_SND_USB_AUDIO \
    --enable CONFIG_VFP \
    --enable CONFIG_VFPv3 \
    --enable CONFIG_NEON \
    --enable CONFIG_KERNEL_MODE_NEON
make ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- olddefconfig >/dev/null

rm -f usr/initramfs_data.cpio usr/initramfs_inc_data usr/initramfs_data.o
make -j20 ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- zImage
ls -lh arch/arm/boot/zImage

echo "=== [4/5] Copying artifacts & packing azera-linux-slot.bin ==="
cp arch/arm/boot/zImage "$DIST/zImage"
cp "$BUILD_ROOT/azera-initramfs.cpio.gz" "$DIST/azera-initramfs.cpio.gz"
cp "$BUILD_ROOT/userspace-bin/azera-fb-ui" "$DIST/azera-fb-ui"
python3 "$BSP/pack_linux_slot.py" \
    --zimage "$DIST/zImage" \
    --dtb "$DIST/omap3-hyundai-azera-hg.dtb" \
    --out "$DIST/azera-linux-slot.bin" \
    --label "Azera-Linux-6.6.166-GMarketPlus"

echo "=== [5/5] Live QEMU ARMv7 Boot & 7-Page 800x480 Screenshot Capture (with Real GA.azmap!) ==="
IMG=/tmp/azera-fb-capture.raw
MAPIMG=/tmp/azera-test-maps.ext4
LOG=/tmp/azera-qemu-boot.log
dd if=/dev/zero of="$IMG" bs=1M count=12 status=none

# Build a real ext4 test USB image holding GA.azmap + GA.azroute + places.azpoi for live map proof!
if [ ! -f "$MAPIMG" ]; then
    mkdir -p /tmp/map-stage/Maps
    cp /mnt/d/AzeraHeadunit/analysis/prototypes/usb-startup/gmarket-showcase/share/Maps/GA.azmap /tmp/map-stage/Maps/GA.azmap
    cp /mnt/d/AzeraHeadunit/analysis/usb-backup-2026-12-14/Maps/GA.azroute /tmp/map-stage/Maps/GA.azroute
    cp /mnt/d/AzeraHeadunit/analysis/usb-backup-2026-12-14/Maps/places.azpoi /tmp/map-stage/Maps/places.azpoi
    mke2fs -q -t ext4 -d /tmp/map-stage "$MAPIMG" 240M
    rm -rf /tmp/map-stage
fi

# Note: QEMU -M virt probes virtio-mmio slots in reverse order, so declare hd1 (maps) first -> /dev/vdb, hd0 (capture) second -> /dev/vda!
timeout 40 qemu-system-arm \
    -M virt -cpu cortex-a7 -m 256 -nographic \
    -kernel "$DIST/zImage" \
    -append "console=ttyAMA0 earlycon=pl011,0x09000000 rdinit=/init azera.selftest=1" \
    -drive "file=$MAPIMG,if=none,format=raw,id=hd1,readonly=on" \
    -device virtio-blk-device,drive=hd1 \
    -drive "file=$IMG,if=none,format=raw,id=hd0" \
    -device virtio-blk-device,drive=hd0 \
    > "$LOG" 2>&1 || true

cp "$LOG" "$DIST/qemu-boot-proof.log"
grep -E "Linux version|AZERA-LINUX|azera-fb-ui|Boot-OK|PASS|\[OK\]|\[MISSING\]" "$LOG" || true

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

with open("/tmp/azera-fb-capture.raw", "rb") as f:
    blob = f.read()

pages = [
    ("Home",     0,           "linux-ui-preview.png"),
    ("Sources",  384 * 4096,  "linux-ui-sources-preview.png"),
    ("Settings", 768 * 4096,  "linux-ui-settings-preview.png"),
    ("Info",     1152 * 4096, "linux-ui-info-preview.png"),
    ("Vehicle",  1536 * 4096, "linux-ui-vehicle-preview.png"),
    ("Map",      1920 * 4096, "linux-ui-map-preview.png"),
    ("Desktop",  2304 * 4096, "linux-ui-desktop-preview.png"),
]
for label, offset, out_name in pages:
    chunk_data = blob[offset:]
    assert chunk_data.startswith(b"P6\n800 480\n255\n"), f"{label}: bad PPM header {chunk_data[:32]!r}"
    hdr_end = chunk_data.index(b"255\n") + 4
    rgb = chunk_data[hdr_end : hdr_end + 800 * 480 * 3]
    out_path = f"/mnt/d/AzeraHeadunit/linux-bsp/dist/{out_name}"
    write_png(out_path, 800, 480, rgb)
    print(f"Saved live QEMU {label:8s} PNG -> {out_path} ({os.path.getsize(out_path)} bytes)")
PYEOF

echo "=== ALL DONE ==="

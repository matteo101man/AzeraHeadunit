#!/usr/bin/env bash
set -euo pipefail

BUILD_ROOT=/root/azera-linux-build
K="$BUILD_ROOT/linux-6.6"
BB="$BUILD_ROOT/busybox-dl/busybox-1.36.1/busybox"
BSP=/mnt/d/AzeraHeadunit/linux-bsp
ROOTFS="$BUILD_ROOT/initramfs-root"
DIST="$BSP/dist"

mkdir -p "$BUILD_ROOT/userspace-bin" "$DIST"

echo "=== [1/5] Cross-compiling Azera ARMv7 Static Userspace Binaries ==="
arm-linux-gnueabihf-gcc -O2 -Wall -Wextra -Werror -static -mcpu=cortex-a8 \
    "$BSP/userspace/azera_fb_ui.c" -lm -o "$BUILD_ROOT/userspace-bin/azera-fb-ui"
arm-linux-gnueabihf-strip "$BUILD_ROOT/userspace-bin/azera-fb-ui"

arm-linux-gnueabihf-gcc -O2 -Wall -Wextra -Werror -static -mcpu=cortex-a8 \
    "$BSP/userspace/azera_boot_ok.c" -o "$BUILD_ROOT/userspace-bin/azera-boot-ok"
arm-linux-gnueabihf-strip "$BUILD_ROOT/userspace-bin/azera-boot-ok"

file "$BUILD_ROOT/userspace-bin/azera-fb-ui" "$BUILD_ROOT/userspace-bin/azera-boot-ok"
ls -lh "$BUILD_ROOT/userspace-bin/azera-fb-ui" "$BUILD_ROOT/userspace-bin/azera-boot-ok"

echo "=== [2/5] Building Lean ARMv7 BusyBox + Azera Initramfs ==="
rm -rf "$ROOTFS"
mkdir -p "$ROOTFS"/{bin,sbin,usr/bin,usr/sbin,etc,proc,sys,dev,tmp,run,root,mnt}

cp "$BB" "$ROOTFS/bin/busybox"
chmod 0755 "$ROOTFS/bin/busybox"

# Create essential BusyBox applet symlinks
for app in sh ash ls cat cp mv rm mkdir rmdir ln chmod chown echo printf \
           mount umount dmesg uname hostname ps top free df du kill sleep \
           grep sed awk head tail wc tr cut sort uniq find xargs vi \
           dd sync hexdump od md5sum sha256sum gzip gunzip tar base64 \
           ifconfig ip ping route netstat wget setsid cttyhack clear reset; do
    ln -sf busybox "$ROOTFS/bin/$app"
done
for app in init halt poweroff reboot modprobe insmod rmmod lsmod mdev swapon swapoff; do
    ln -sf ../bin/busybox "$ROOTFS/sbin/$app"
done

cp "$BUILD_ROOT/userspace-bin/azera-fb-ui" "$ROOTFS/usr/bin/azera-fb-ui"
cp "$BUILD_ROOT/userspace-bin/azera-boot-ok" "$ROOTFS/usr/bin/azera-boot-ok"
chmod 0755 "$ROOTFS/usr/bin/azera-fb-ui" "$ROOTFS/usr/bin/azera-boot-ok"

# Normalize CRLF -> LF for init, inittab, motd
tr -d '\r' < "$BSP/userspace/init" > "$ROOTFS/init"
chmod 0755 "$ROOTFS/init"
tr -d '\r' < "$BSP/userspace/inittab" > "$ROOTFS/etc/inittab"
tr -d '\r' < "$BSP/userspace/motd" > "$ROOTFS/etc/motd"

# Basic /etc/passwd and /etc/group
cat > "$ROOTFS/etc/passwd" << 'EOF'
root:x:0:0:root:/root:/bin/sh
EOF
cat > "$ROOTFS/etc/group" << 'EOF'
root:x:0:
EOF

# Create initial device nodes so kernel opens /dev/console with zero warnings
mknod -m 600 "$ROOTFS/dev/console" c 5 1
mknod -m 666 "$ROOTFS/dev/null" c 1 3

(cd "$ROOTFS" && find . -print0 | cpio --null -ov --format=newc --owner=0:0 > "$BUILD_ROOT/azera-initramfs.cpio" 2>/dev/null)
gzip -9 -c "$BUILD_ROOT/azera-initramfs.cpio" > "$BUILD_ROOT/azera-initramfs.cpio.gz"
ls -lh "$BUILD_ROOT/azera-initramfs.cpio" "$BUILD_ROOT/azera-initramfs.cpio.gz"

echo "=== [3/5] Syncing Azera Drivers & DTS into Mainline Linux 6.6 LTS ==="
mkdir -p "$K/drivers/misc/azera"
cp "$BSP"/drivers/azera_*.c "$K/drivers/misc/azera/"
cp "$BSP/Kconfig" "$K/drivers/misc/azera/Kconfig"

cat > "$K/drivers/misc/azera/Makefile" << 'EOF'
# SPDX-License-Identifier: GPL-2.0-only
obj-$(CONFIG_AZERA_MICOM)         += azera_micom.o
obj-$(CONFIG_AZERA_SAF7730)       += azera_saf7730.o
obj-$(CONFIG_AZERA_SPI_BACKLIGHT) += azera_spi_backlight.o
obj-$(CONFIG_AZERA_DIGEN_TOUCH)   += azera_digen_touch.o
EOF

cp "$BSP/dts/omap3-hyundai-azera-hg.dts" "$K/arch/arm/boot/dts/ti/omap/"

echo "=== [4/5] Configuring OMAP3530 + QEMU virt Multiplatform ARMv7 Kernel ==="
cd "$K"
make ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- omap2plus_defconfig >/dev/null

# Trim non-OMAP3 TI SoC families & heavy debug bloat for compact fast zImage
scripts/config \
    --disable CONFIG_ARCH_OMAP2 \
    --disable CONFIG_ARCH_OMAP4 \
    --disable CONFIG_SOC_OMAP5 \
    --disable CONFIG_SOC_AM33XX \
    --disable CONFIG_SOC_AM43XX \
    --disable CONFIG_SOC_DRA7XX \
    --disable CONFIG_SOC_TI81XX \
    --disable CONFIG_DEBUG_INFO \
    --disable CONFIG_DEBUG_INFO_DWARF_TOOLCHAIN_DEFAULT \
    --enable  CONFIG_DEBUG_INFO_NONE \
    --disable CONFIG_MODULES \
    --disable CONFIG_WIRELESS \
    --disable CONFIG_WLAN \
    --disable CONFIG_BT \
    --disable CONFIG_NFS_FS \
    --disable CONFIG_CIFS \
    --disable CONFIG_BTRFS_FS \
    --disable CONFIG_XFS_FS \
    --disable CONFIG_F2FS_FS \
    --disable CONFIG_REISERFS_FS \
    --disable CONFIG_OCFS2_FS \
    --disable CONFIG_GFS2_FS \
    --disable CONFIG_UBIFS_FS \
    --disable CONFIG_MTD_UBI \
    --disable CONFIG_SECURITY \
    --disable CONFIG_KPROBES \
    --disable CONFIG_FTRACE \
    --disable CONFIG_PERF_EVENTS \
    --disable CONFIG_IPV6 \
    --disable CONFIG_NETFILTER \
    --disable CONFIG_CAN \
    --disable CONFIG_SND_HDA_INTEL \
    --disable CONFIG_DRM_TI_TFP410 \
    --disable CONFIG_DRM_DISPLAY_CONNECTOR \
    --disable CONFIG_DRM_SIMPLE_BRIDGE \
    --disable CONFIG_VIDEO_TI_CAL \
    --disable CONFIG_VIDEO_TI_VPE \
    --disable CONFIG_MEDIA_TUNER \
    --disable CONFIG_MEDIA_DIGITAL_TV_SUPPORT

# Enable OMAP3530 + QEMU virt + all required subsystems & all 4 Azera drivers built-in (=y)
scripts/config \
    --enable CONFIG_ARCH_OMAP3 \
    --enable CONFIG_ARCH_VIRT \
    --enable CONFIG_ARM_APPENDED_DTB \
    --enable CONFIG_ARM_ATAG_DTB_COMPAT \
    --enable CONFIG_KERNEL_XZ \
    --enable CONFIG_PRINTK \
    --enable CONFIG_EARLY_PRINTK \
    --enable CONFIG_SERIAL_8250 \
    --enable CONFIG_SERIAL_8250_OMAP \
    --enable CONFIG_SERIAL_8250_CONSOLE \
    --enable CONFIG_SERIAL_8250_OMAP_TTYO_FIXUP \
    --enable CONFIG_SERIAL_AMBA_PL011 \
    --enable CONFIG_SERIAL_AMBA_PL011_CONSOLE \
    --enable CONFIG_SERIAL_DEV_BUS \
    --enable CONFIG_SERIAL_DEV_CTRL_TTYPORT \
    --enable CONFIG_DRM \
    --enable CONFIG_DRM_OMAP \
    --enable CONFIG_OMAP2_DSS_DPI \
    --enable CONFIG_DRM_PANEL_SIMPLE \
    --enable CONFIG_DRM_FBDEV_EMULATION \
    --enable CONFIG_FB \
    --enable CONFIG_BACKLIGHT_CLASS_DEVICE \
    --enable CONFIG_VIRTIO \
    --enable CONFIG_VIRTIO_MMIO \
    --enable CONFIG_VIRTIO_BLK \
    --enable CONFIG_DRM_VIRTIO_GPU \
    --enable CONFIG_MMC \
    --enable CONFIG_MMC_BLOCK \
    --enable CONFIG_MMC_OMAP_HS \
    --enable CONFIG_SPI \
    --enable CONFIG_SPI_OMAP24XX \
    --enable CONFIG_I2C \
    --enable CONFIG_I2C_OMAP \
    --enable CONFIG_TWL4030_CORE \
    --enable CONFIG_TWL4030_POWER \
    --enable CONFIG_REGULATOR_TWL4030 \
    --enable CONFIG_REGULATOR_FIXED_VOLTAGE \
    --enable CONFIG_OMAP_GPMC \
    --enable CONFIG_USB \
    --enable CONFIG_USB_SUPPORT \
    --enable CONFIG_USB_MUSB_HDRC \
    --enable CONFIG_USB_MUSB_OMAP2PLUS \
    --enable CONFIG_USB_MUSB_HOST \
    --enable CONFIG_PHY_TWL4030_USB \
    --enable CONFIG_SCSI \
    --enable CONFIG_BLK_DEV_SD \
    --enable CONFIG_USB_STORAGE \
    --enable CONFIG_HID \
    --enable CONFIG_HID_GENERIC \
    --enable CONFIG_USB_HID \
    --enable CONFIG_INPUT_JOYDEV \
    --enable CONFIG_USB_NET_DRIVERS \
    --enable CONFIG_USB_USBNET \
    --enable CONFIG_USB_NET_CDCETHER \
    --enable CONFIG_USB_NET_RNDIS_HOST \
    --enable CONFIG_SOUND \
    --enable CONFIG_SND \
    --enable CONFIG_SND_PCM_OSS \
    --enable CONFIG_SND_USB_AUDIO \
    --enable CONFIG_SND_SOC \
    --enable CONFIG_SND_SOC_OMAP_MCBSP \
    --enable CONFIG_SND_SOC_TI_SDMA_PCM \
    --enable CONFIG_MEDIA_SUPPORT \
    --enable CONFIG_MEDIA_CAMERA_SUPPORT \
    --enable CONFIG_VIDEO_DEV \
    --enable CONFIG_V4L_PLATFORM_DRIVERS \
    --enable CONFIG_VIDEO_OMAP3 \
    --enable CONFIG_VIDEO_ADV7180 \
    --enable CONFIG_INPUT \
    --enable CONFIG_INPUT_EVDEV \
    --enable CONFIG_INPUT_TOUCHSCREEN \
    --enable CONFIG_EXT4_FS \
    --enable CONFIG_VFAT_FS \
    --enable CONFIG_EXFAT_FS \
    --enable CONFIG_VFP \
    --enable CONFIG_VFPv3 \
    --enable CONFIG_NEON \
    --enable CONFIG_KERNEL_MODE_NEON \
    --enable CONFIG_NLS_CODEPAGE_437 \
    --enable CONFIG_NLS_ISO8859_1 \
    --enable CONFIG_BLK_DEV_INITRD \
    --enable CONFIG_DEVTMPFS \
    --enable CONFIG_DEVTMPFS_MOUNT \
    --enable CONFIG_TMPFS \
    --enable CONFIG_PROC_FS \
    --enable CONFIG_SYSFS \
    --enable CONFIG_INITRAMFS_COMPRESSION_NONE \
    --set-str CONFIG_INITRAMFS_SOURCE "$BUILD_ROOT/azera-initramfs.cpio" \
    --enable CONFIG_AZERA_MICOM \
    --enable CONFIG_AZERA_SAF7730 \
    --enable CONFIG_AZERA_SPI_BACKLIGHT \
    --enable CONFIG_AZERA_DIGEN_TOUCH

make ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- olddefconfig >/dev/null

echo "=== Verified Key Kernel Config Symbols ==="
grep -E '^(CONFIG_ARCH_OMAP3|CONFIG_ARCH_VIRT|CONFIG_SERIAL_8250_OMAP|CONFIG_SERIAL_AMBA_PL011|CONFIG_DRM_OMAP|CONFIG_DRM_VIRTIO_GPU|CONFIG_VIRTIO_BLK|CONFIG_MMC_OMAP_HS|CONFIG_SPI_OMAP24XX|CONFIG_I2C_OMAP|CONFIG_USB_MUSB_OMAP2PLUS|CONFIG_SND_SOC_OMAP_MCBSP|CONFIG_VIDEO_ADV7180|CONFIG_VIDEO_OMAP3|CONFIG_INPUT_EVDEV|CONFIG_BLK_DEV_INITRD|CONFIG_INITRAMFS_SOURCE|CONFIG_AZERA_)' .config

echo "=== [5/5] Compiling Linux 6.6 LTS zImage + omap3-hyundai-azera-hg.dtb ==="
# First verify our 4 Azera drivers compile cleanly with -Wall -Werror
make -j20 ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- prepare scripts
make -j4  ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- KCFLAGS="-Wall -Werror" drivers/misc/azera/

# Now build full zImage and DTB
make -j20 ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- zImage ti/omap/omap3-hyundai-azera-hg.dtb

ls -lh arch/arm/boot/zImage arch/arm/boot/dts/ti/omap/omap3-hyundai-azera-hg.dtb
echo "=== BUILD COMPLETE ==="

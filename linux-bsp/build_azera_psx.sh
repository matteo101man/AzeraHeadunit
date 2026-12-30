#!/usr/bin/env bash
set -euo pipefail

PSX_DIR=/root/azera-psx-build/pcsx_rearmed
BSP=/mnt/d/AzeraHeadunit/linux-bsp
OUT_BIN=/root/azera-psx-build/azera-psx

echo "=== [1/2] Cross-compiling PCSX-ReARMed (ARMv7 Cortex-A8 + ari64 Dynarec + NEON GPU ASM) ==="
cd "$PSX_DIR"
make -f Makefile.libretro clean >/dev/null 2>&1 || true

# Pass Cortex-A8 + NEON flags via environment CFLAGS so Makefile.libretro appends its -I/-D flags cleanly
CFLAGS="-O2 -marm -mcpu=cortex-a8 -mtune=cortex-a8 -mfpu=neon -mfloat-abi=hard -fomit-frame-pointer" \
make -j20 -f Makefile.libretro \
    platform=unix \
    CC=arm-linux-gnueabihf-gcc \
    CXX=arm-linux-gnueabihf-g++ \
    AR=arm-linux-gnueabihf-ar \
    ARCH=arm \
    DYNAREC=ari64 \
    BUILTIN_GPU=neon \
    HAVE_NEON_ASM=1 \
    HAVE_CHD=0 \
    HAVE_PHYSICAL_CDROM=0 \
    USE_ASYNC_CDROM=0 \
    USE_ASYNC_GPU=0 \
    USE_ASYNC_SPU=0 \
    USE_LIBRETRO_VFS=0 \
    STATIC_LINKING=1 \
    TARGET=libpcsx_rearmed_azera.a

# Archive all compiled objects into static libpcsx_rearmed_azera.a if Makefile produced an .so instead
if [ ! -f libpcsx_rearmed_azera.a ] || file libpcsx_rearmed_azera.a | grep -qi "shared object"; then
    rm -f libpcsx_rearmed_azera.a
    find obj/libretro-unix-arm -name '*.o' -print0 | xargs -0 arm-linux-gnueabihf-ar rcs libpcsx_rearmed_azera.a
fi
ls -lh libpcsx_rearmed_azera.a

echo "=== [2/2] Linking standalone static ARMv7 azera-psx binary ==="
arm-linux-gnueabihf-gcc -O2 -Wall -Wextra -marm -mcpu=cortex-a8 -mfpu=neon -mfloat-abi=hard \
    -static "$BSP/userspace/azera_psx.c" libpcsx_rearmed_azera.a \
    -lpthread -lm -ldl -o "$OUT_BIN"
arm-linux-gnueabihf-strip "$OUT_BIN"
file "$OUT_BIN"
ls -lh "$OUT_BIN"
cp "$OUT_BIN" "$BSP/dist/azera-psx"
echo "=== AZERA-PSX BUILD COMPLETE ==="

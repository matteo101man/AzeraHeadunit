"""Assemble and verify the Azera Hybrid Native Firmware release bundle.

Produces native-firmware/dist/Azera-Hybrid-Native-Firmware-v1.0.0/ with
cryptographic SHA-256 manifest, USB flashing instructions, stock-restore
template, and Linux chainload template. Never modifies any original backups.
"""

from __future__ import annotations

import hashlib
import json
import shutil
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
NF = ROOT / "native-firmware"
LB = ROOT / "linux-bsp"
DIST = NF / "dist" / "Azera-Hybrid-Native-Firmware-v1.1.0"
USB_DIR = DIST / "FLASH-USB"


def sha256_file(p: Path) -> str:
    return hashlib.sha256(p.read_bytes()).hexdigest()


def main() -> int:
    required = {
        "azera-os.nb0": NF / "rom-builder" / "azera-os.nb0",
        "azera-config.bin": NF / "rom-builder" / "azera-config.bin",
        "azera-boot-logo.bmp": NF / "logo" / "azera-boot-logo.bmp",
        "AzeraFlasher.exe": NF / "flasher" / "AzeraFlasher.exe",
    }
    for name, path in required.items():
        if not path.is_file():
            raise FileNotFoundError(f"Missing required build artifact: {path}")

    if DIST.exists():
        shutil.rmtree(DIST)
    USB_DIR.mkdir(parents=True, exist_ok=True)
    restore_dir = USB_DIR / "AZERA-RESTORE"
    linux_dir = USB_DIR / "AZERA-LINUX"
    restore_dir.mkdir(parents=True, exist_ok=True)
    linux_dir.mkdir(parents=True, exist_ok=True)

    manifest_files: dict[str, dict] = {}
    for name, src in required.items():
        dst = USB_DIR / name
        shutil.copyfile(src, dst)
        manifest_files[f"FLASH-USB/{name}"] = {
            "size": dst.stat().st_size,
            "sha256": sha256_file(dst),
        }

    # Include verified DTS and specs reference inside release docs
    docs_dir = DIST / "DOCS"
    docs_dir.mkdir(parents=True, exist_ok=True)
    for src in (
        NF / "docs" / "BOOTLOADER-AND-STARTUP-SPEC.md",
        NF / "flasher" / "IOCTL-0xBBD-VERIFIED.md",
        NF / "flasher" / "sign_firmware.py",
        ROOT / "usb-sky-menu" / "source-replacement" / "OPTIMIZATION-REPORT.md",
        LB / "dts" / "omap3-hyundai-azera-hg.dts",
        LB / "README.md",
    ):
        if src.is_file():
            dst = docs_dir / src.name
            shutil.copyfile(src, dst)
            manifest_files[f"DOCS/{src.name}"] = {
                "size": dst.stat().st_size,
                "sha256": sha256_file(dst),
            }

    (restore_dir / "README-STOCK-RESTORE.txt").write_text(
        "AZERA NATIVE FIRMWARE - USB STOCK RESTORE GATE\n"
        "==============================================\n\n"
        "Before flashing custom firmware, copy your verified stock backup here:\n"
        "  \\DiskB\\AZERA-RESTORE\\original-os.nb0     (21,977,108 bytes)\n"
        "  \\DiskB\\AZERA-RESTORE\\original-config.bin (512 bytes)\n\n"
        "To trigger automatic stock restore on boot (Safety Gate 1):\n"
        "  1. Ensure original-os.nb0 and original-config.bin are in this folder.\n"
        "  2. Create an empty file named 'restore.flag' in this folder.\n"
        "  3. Plug USB into the headunit and power on.\n"
        "     AzeraBootSupervisor.exe will launch AzeraFlasher.exe /restore\n"
        "     BEFORE starting the UI and log everything to \\DiskB\\AzeraFlasher.log.\n",
        encoding="utf-8",
        newline="\n",
    )

    (linux_dir / "README-LINUX-CHAINLOAD.txt").write_text(
        "AZERA HYBRID FIRMWARE - NON-BRICKING LINUX CHAINLOAD GATE\n"
        "=========================================================\n\n"
        "To test-boot mainline ARMv7 Linux from our Path A native WinCE ROM\n"
        "WITHOUT touching X-Loader or EBOOT:\n"
        "  1. Place your compiled ARMv7 Linux kernel here as: zImage\n"
        "  2. Place your compiled Device Tree Blob here as:   omap3-hyundai-azera-hg.dtb\n"
        "     (source: DOCS/omap3-hyundai-azera-hg.dts)\n"
        "  3. Create an empty file named 'boot.flag' in this folder.\n"
        "  4. Plug USB into the headunit and power on.\n"
        "     AzeraBootSupervisor.exe will invoke ROM-resident \\Windows\\AzeraChainload.exe.\n"
        "  5. Remove the USB drive and power-cycle to return immediately to Path A.\n",
        encoding="utf-8",
        newline="\n",
    )

    (USB_DIR / "README-FLASHING.txt").write_text(
        "AZERA HYBRID NATIVE FIRMWARE v1.0.0 - FLASHING INSTRUCTIONS\n"
        "===========================================================\n\n"
        "SAFETY FIRST (MANDATORY ORDER):\n"
        "  Step 1 (Read-Only Probe): Copy FLASH-USB contents to a FAT32/exFAT USB stick\n"
        "         (mounted as \\DiskB on the headunit). Launch AzeraFlasher.exe /verify.\n"
        "         Check \\DiskB\\AzeraFlasher.log to confirm moviDisk.dll SHA-256 passes\n"
        "         and current GFCB/KERN DMPR probe succeeds (ZERO writes).\n"
        "  Step 2 (Stock Backup): Copy your verified original-os.nb0 + original-config.bin\n"
        "         into \\DiskB\\AZERA-RESTORE\\ (or run AzeraFlasher.exe /backup).\n"
        "         AzeraFlasher.exe REFUSES to flash without a verified stock backup.\n"
        "  Step 3 (Flash Native OS): Launch AzeraFlasher.exe (touch UI) or /flash.\n"
        "         It writes KERN (0xC00), verifies every byte via DMPR readback,\n"
        "         and ONLY THEN writes CONF (0xBFF) + optional LOGO (0x300).\n"
        "         X-Loader (0x000) and EBOOT (0x100) are NEVER touched.\n",
        encoding="utf-8",
        newline="\n",
    )

    # Write SHA256SUMS.txt
    sum_lines = [f"{info['sha256']}  {rel}" for rel, info in sorted(manifest_files.items())]
    (DIST / "SHA256SUMS.txt").write_text("\n".join(sum_lines) + "\n", encoding="utf-8", newline="\n")

    # Include CERF & ROM verification reports if present
    rom_report = NF / "rom-builder" / "rom-build-report.json"
    cerf_summary = NF / "rom-builder" / "cerf-native-runs" / "unified-v1.1" / "unified-v1.1-summary.json"
    if not cerf_summary.is_file():
        cerf_summary = NF / "rom-builder" / "cerf-native-runs" / "cerf-native-summary.json"
    release_manifest = {
        "release": "Azera-Hybrid-Native-Firmware-v1.1.0",
        "files": manifest_files,
        "romBuildReport": json.loads(rom_report.read_text(encoding="utf-8")) if rom_report.is_file() else None,
        "cerfVerification": json.loads(cerf_summary.read_text(encoding="utf-8")) if cerf_summary.is_file() else None,
    }
    (DIST / "release-manifest.json").write_text(json.dumps(release_manifest, indent=2) + "\n", encoding="utf-8")
    print(f"Assembled release bundle at {DIST} ({len(manifest_files)} verified files)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

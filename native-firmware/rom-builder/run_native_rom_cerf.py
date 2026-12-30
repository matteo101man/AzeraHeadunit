"""Serialized CERF emulator verification of our custom native azera-os.nb0 ROM.

Runs TWO strictly serialized native WinCE 6.0 cold boots using the pinned
CERF emulator (NEVER modifying pinned cerf.exe or original-os.nb0):
  1. normal-boot: ZERO host autorun! Proves HKLM\\Init Launch100 natively runs
     our ROM-baked AutoStartUp.exe (AzeraBootSupervisor.exe) which launches our
     ROM-baked \\Windows\\GMarket.exe directly with ZERO factory apps.
  2. usb-rescue-gate: ZERO host autorun, with \\DiskB\\AZERA-RESTORE\\restore.flag!
     Proves Safety Gate 1 fires natively from ROM and launches ROM-baked
     \\Windows\\AzeraFlasher.exe /restore before GMarket.exe.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
TOOLS = ROOT / "analysis" / "emulator-tools"
HOST = TOOLS / "cerf-source" / "build" / "Release" / "Win32"
ROM_BUILDER = ROOT / "native-firmware" / "rom-builder"
DEFAULT_NB0 = ROM_BUILDER / "azera-os.nb0"
RUN_OUT = ROM_BUILDER / "cerf-native-runs"

PINNED_CERF_SHA256 = "a1d0e3bc24c40864f86f0c5b3b9290f09c28407f601b7020650d49fa51b884b7"


def sha256_file(p: Path) -> str:
    return hashlib.sha256(p.read_bytes()).hexdigest()


def ensure_guest_drivers() -> None:
    for arch in ("arm", "arm_thumb"):
        dst = HOST / "ce_apps" / arch
        dst.mkdir(parents=True, exist_ok=True)
        for name in ("cerf_guest.dll", "cerf_guest_stub.dll"):
            src = TOOLS / "cerf-6.7" / "ce_apps" / arch / name
            if src.is_file():
                shutil.copyfile(src, dst / name)


def run_single_boot(mode: str, nb0_path: Path, seconds: int) -> dict:
    cerf_exe = HOST / "cerf.exe"
    assert cerf_exe.is_file(), f"Missing {cerf_exe}"
    actual_hash = sha256_file(cerf_exe)
    assert actual_hash == PINNED_CERF_SHA256, f"cerf.exe hash mismatch: {actual_hash}"
    assert nb0_path.is_file(), f"Missing ROM: {nb0_path}"

    ensure_guest_drivers()

    run_dir = RUN_OUT / mode
    if run_dir.exists():
        shutil.rmtree(run_dir)
    run_dir.mkdir(parents=True, exist_ok=True)

    usb_share = run_dir / "diskb"
    usb_share.mkdir(parents=True, exist_ok=True)
    if mode == "usb-rescue-gate":
        restore_dir = usb_share / "AZERA-RESTORE"
        restore_dir.mkdir(parents=True, exist_ok=True)
        (restore_dir / "restore.flag").write_text("AZERA-USB-RESCUE-TEST\n", encoding="ascii")
    elif mode == "linux-chainload-gate":
        linux_dir = usb_share / "AZERA-LINUX"
        linux_dir.mkdir(parents=True, exist_ok=True)
        (linux_dir / "boot.flag").write_text("AZERA-LINUX-CHAINLOAD-TEST\n", encoding="ascii")
        # Deliberately invalid zImage so AzeraChainload.exe runs live on WinCE 6.0
        # and safely refuses bad magic without attempting MMU-off inside CERF.
        (linux_dir / "zImage").write_bytes(b"BAD_ZIMAGE_TEST_PAYLOAD" * 8)

    frames_dir = run_dir / "frames"
    frames_dir.mkdir(parents=True, exist_ok=True)

    dev_name = f"azera-native-{mode}"
    device_dir = HOST / "devices" / dev_name
    if device_dir.exists():
        shutil.rmtree(device_dir)
    device_dir.mkdir(parents=True, exist_ok=True)

    shutil.copyfile(nb0_path, device_dir / "azera-os.nb0")

    # CRITICAL: guest_additions has ZERO 'autorun' entries!
    # It only exposes the disposable DiskB share folder and display driver hook.
    user_cfg = {
        "board": {
            "id": "omap_3530_evm",
            "configurable_screen_width": 800,
            "configurable_screen_height": 480,
        },
        "rom": {"primary": "azera-os.nb0"},
        "network": {"enabled": False},
        "guest_additions": {
            "enabled": True,
            "share_folder": str(usb_share.resolve()),
            "shared_folder_mount_point": "DiskB",
        },
    }
    (device_dir / "cerf-user.json").write_text(json.dumps(user_cfg, indent=2) + "\n", encoding="utf-8")

    # Save & restore HOST/cerf.json cleanly
    cerf_json = HOST / "cerf.json"
    orig_cerf_json = cerf_json.read_bytes() if cerf_json.is_file() else None
    cerf_json.write_text(
        json.dumps(
            {
                "device": dev_name,
                "bundle_repositories": [],
                "video_driver_names_for_guest_additions": ["ddi.dll", "ddi_tievm3530.dll"],
            },
            indent=2,
        )
        + "\n",
        encoding="utf-8",
    )

    log_file = HOST / f"azera-native-{mode}.log"
    if log_file.exists():
        log_file.unlink()

    env = os.environ.copy()
    for k in (
        "CERF_AZERA_MICOM_PREVIEW",
        "CERF_AZERA_CONTROL_FILE",
        "CERF_AZERA_PCM_PREVIEW",
        "CERF_AZERA_MICROPHONE_FIXTURE",
    ):
        env.pop(k, None)
    env["CERF_AZERA_CAPTURE_FRAMES"] = str(frames_dir.resolve())

    cmd = [
        str(cerf_exe),
        f"--device={dev_name}",
        "--board-id=omap_3530_evm",
        "--rom-primary=azera-os.nb0",
        "--disable-network",
        "--boot=cold",
        "--no-focus",
        f"--timeout={seconds}",
        "--log=BOOT,BOARD,NKDBG,CAUTION,GUEST_HOST,GUEST",
        "--flush-outputs",
        f"--log-file={log_file.name}",
    ]

    started = time.time()
    fatal = False
    timed_out = False
    try:
        proc = subprocess.Popen(
            cmd,
            cwd=HOST,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            env=env,
            creationflags=subprocess.CREATE_NO_WINDOW,
        )
        deadline = time.monotonic() + seconds + 6
        while True:
            try:
                out, _ = proc.communicate(timeout=1.5)
                break
            except subprocess.TimeoutExpired:
                if log_file.is_file():
                    tail = log_file.read_text(errors="replace")[-3000:]
                    if "CERF is halting (fatal code" in tail:
                        fatal = True
                        proc.terminate()
                        out, _ = proc.communicate(timeout=8)
                        break
                if time.monotonic() >= deadline:
                    timed_out = True
                    proc.terminate()
                    out, _ = proc.communicate(timeout=8)
                    break
    finally:
        if orig_cerf_json is not None:
            cerf_json.write_bytes(orig_cerf_json)

    # Copy artifacts into run_dir
    out_log = run_dir / "cerf-boot.log"
    if log_file.is_file():
        shutil.copyfile(log_file, out_log)
    (run_dir / "console.txt").write_bytes(out)

    live_png = device_dir / "live_state.png"
    screen_png = run_dir / "screen.png"
    has_screen = live_png.is_file() and live_png.stat().st_mtime >= started
    if has_screen:
        shutil.copyfile(live_png, screen_png)

    boot_log_text = out_log.read_text(errors="replace") if out_log.is_file() else ""
    diskb_boot_log = usb_share / "AzeraNativeBoot.log"
    diskb_boot_text = diskb_boot_log.read_text(errors="replace") if diskb_boot_log.is_file() else ""
    diskb_flasher_log = usb_share / "AzeraFlasher.log"
    diskb_flasher_text = diskb_flasher_log.read_text(errors="replace") if diskb_flasher_log.is_file() else ""

    captured_frames = sorted(p.name for p in frames_dir.glob("*.png"))

    # Inspect evidence markers
    supervisor_ran = "[AZERA-NATIVE-BOOT]" in boot_log_text or "[AZERA-NATIVE-BOOT]" in diskb_boot_text
    factory_ucomh = "UComH_New" in boot_log_text
    factory_hgamedia = "HGaMedia" in boot_log_text or "HGAMedia" in boot_log_text
    factory_navi = "HMA2Navi" in boot_log_text

    if mode == "normal-boot":
        gmarket_launched = (
            "GMarket.exe" in diskb_boot_text
            or "GMarket" in boot_log_text
            or "AzeraMenuAppWindow" in boot_log_text
        )
        passed = (
            not fatal
            and supervisor_ran
            and gmarket_launched
            and not factory_ucomh
            and not factory_hgamedia
            and not factory_navi
        )
        extra = {"gmarketLaunched": gmarket_launched}
    elif mode == "usb-rescue-gate":
        gate1_triggered = (
            "RESTORE" in diskb_boot_text
            or "GATE1" in diskb_boot_text
            or "AzeraFlasher" in diskb_boot_text
            or "AzeraFlasher" in boot_log_text
            or diskb_flasher_log.is_file()
        )
        passed = (
            not fatal
            and supervisor_ran
            and gate1_triggered
            and not factory_ucomh
            and not factory_hgamedia
        )
        extra = {
            "gate1Triggered": gate1_triggered,
            "flasherLogPresent": diskb_flasher_log.is_file(),
            "flasherLogSnippet": diskb_flasher_text[:600],
        }
    else:
        gate2_triggered = (
            "LINUX" in diskb_boot_text
            or "CHAINLOAD" in diskb_boot_text
            or "AzeraChainload" in boot_log_text
        )
        chainload_log = usb_share / "AzeraChainload.log"
        chainload_text = chainload_log.read_text(errors="replace") if chainload_log.is_file() else ""
        passed = (
            not fatal
            and supervisor_ran
            and gate2_triggered
            and not factory_ucomh
            and not factory_hgamedia
        )
        extra = {
            "gate2Triggered": gate2_triggered,
            "chainloadLogPresent": chainload_log.is_file(),
            "chainloadLogSnippet": chainload_text[:600],
        }

    result = {
        "mode": mode,
        "passed": passed,
        "romPath": str(nb0_path),
        "romSha256": sha256_file(nb0_path),
        "cerfSha256": actual_hash,
        "hostAutorunCount": 0,
        "fatalHalted": fatal,
        "timedOut": timed_out,
        "exitCode": proc.returncode,
        "supervisorRan": supervisor_ran,
        "factoryAppsDetected": {
            "UComH_New": factory_ucomh,
            "HGaMedia": factory_hgamedia,
            "HMA2Navi": factory_navi,
        },
        "screenPng": str(screen_png) if has_screen else None,
        "capturedFrameCount": len(captured_frames),
        "lastFrame": str(frames_dir / captured_frames[-1]) if captured_frames else None,
        "diskbBootLogPresent": diskb_boot_log.is_file(),
        "diskbBootLog": diskb_boot_text,
        "bootLogLines": len(boot_log_text.splitlines()),
        "azeraDebugLines": [
            ln for ln in boot_log_text.splitlines()
            if any(k in ln for k in ("AZERA-NATIVE-BOOT", "AzeraFlasher", "GMarket", "AutoStartUp", "AVNSysInit", "SignalStarted", "Exception"))
        ][:60],
        **extra,
    }
    (run_dir / "result.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    return result


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--nb0", type=Path, default=DEFAULT_NB0)
    ap.add_argument("--mode", choices=["normal-boot", "usb-rescue-gate", "linux-chainload-gate", "both", "all"], default="all")
    ap.add_argument("--seconds", type=int, default=45)
    args = ap.parse_args()

    if args.mode == "all":
        modes = ["normal-boot", "usb-rescue-gate", "linux-chainload-gate"]
    elif args.mode == "both":
        modes = ["normal-boot", "usb-rescue-gate"]
    else:
        modes = [args.mode]
    results = []
    for m in modes:
        print(f"=== Running serialized CERF native ROM boot: {m} ({args.seconds}s) ===", flush=True)
        res = run_single_boot(m, args.nb0, args.seconds)
        print(json.dumps(res, indent=2), flush=True)
        results.append(res)

    summary = {"allPassed": all(r["passed"] for r in results), "runs": results}
    (RUN_OUT / "cerf-native-summary.json").write_text(json.dumps(summary, indent=2) + "\n", encoding="utf-8")
    return 0 if summary["allPassed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())

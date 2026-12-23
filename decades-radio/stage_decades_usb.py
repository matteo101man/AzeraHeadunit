"""Safely update GMarket.exe + AzeraMusic.exe + manifest.txt on the verified Azera USB stick
to enable Decades Radio (version 2.0.25), preserving backups locally and SHA-256 verifying
every staged file (modeled on usb-sky-menu/source-replacement/install/stage_navigation_usb.py).
"""
from pathlib import Path
from datetime import datetime, timezone
import hashlib, json, os, shutil, subprocess

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
SRC = ROOT / "usb-sky-menu" / "source-replacement"
USB = Path("E:/")
SETUP = USB / "GMarketSetup"


def sha(p):
    h = hashlib.sha256()
    with Path(p).open("rb") as f:
        for b in iter(lambda: f.read(1024 * 1024), b""):
            h.update(b)
    return h.hexdigest()


def identity():
    r = subprocess.run(
        ["powershell", "-NoProfile", "-Command",
         "Get-Partition -DriveLetter E | Get-Disk | Select-Object SerialNumber,BusType,IsBoot,IsSystem,Size | ConvertTo-Json -Compress"],
        check=True, capture_output=True, text=True,
    )
    d = json.loads(r.stdout)
    assert d["BusType"] == "USB" and not d["IsBoot"] and not d["IsSystem"] and d["SerialNumber"].strip() == "0169321297915182619", d
    return d


def main():
    disk = identity()
    assert SETUP.is_dir(), SETUP
    build = json.loads((ROOT / "usb-sky-menu/GMarket-replacement-v1-candidate/build-validation.json").read_text())
    app = ROOT / "usb-sky-menu/GMarket-replacement-v1-candidate/GMarket.exe"
    music = ROOT / "iphone-usb/decoder/build/AzeraMusic.exe"
    assert build["originalROMImportsVerified"] and sha(app) == build["sha256"]
    for name, digest in build["sourceFilesSHA256"].items():
        assert sha(SRC / name) == digest, ("App build out of date", name)
    assert music.is_file(), music
    assert json.loads((SRC / "build/decades-radio/validation.json").read_text())["passed"]
    assert json.loads((SRC / "build/touch-layout-tests/validation.json").read_text())["status"] == "pass"

    old = (SETUP / "manifest.txt").read_text("ascii")
    entries = []
    for line in old.splitlines():
        if not line or line.startswith("version="):
            continue
        name, size, digest = line.split()
        assert Path(name).name == name and ".." not in name
        f = SETUP / name
        assert f.stat().st_size == int(size) and sha(f) == digest, ("Existing USB manifest mismatch", name)
        entries.append((name, int(size), digest))
    assert any(n == "GMarket.exe" for n, s, d in entries)
    assert any(n == "AzeraMusic.exe" for n, s, d in entries)

    stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ")
    backup = ROOT / "analysis/usb-decades-backups" / stamp
    backup.mkdir(parents=True)
    local = HERE / "staged" / "setup"
    local.mkdir(parents=True, exist_ok=True)

    app_sha, music_sha = sha(app), sha(music)
    new_lines = ["version=2.0.34"]
    for n, s, d in entries:
        if n == "GMarket.exe":
            new_lines.append(f"{n} {app.stat().st_size} {app_sha}")
        elif n == "AzeraMusic.exe":
            new_lines.append(f"{n} {music.stat().st_size} {music_sha}")
        else:
            new_lines.append(f"{n} {s} {d}")
    manifest = local / "manifest.txt"
    manifest.write_bytes(("\r\n".join(new_lines) + "\r\n").encode("ascii"))

    files = [
        (app, SETUP / "GMarket.exe"),
        (music, SETUP / "AzeraMusic.exe"),
        (manifest, SETUP / "manifest.txt"),
    ]
    records = []
    for source, target in files:
        assert USB.resolve() in target.resolve().parents and target.parent.is_dir()
        rel = target.relative_to(USB)
        oldhash = None
        if target.exists():
            saved = backup / rel
            saved.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(target, saved)
            oldhash = sha(target)
            assert sha(saved) == oldhash
        stage = target.with_name(target.name + ".decstage")
        assert not stage.exists(), stage
        with source.open("rb") as fi, stage.open("xb") as fo:
            shutil.copyfileobj(fi, fo, 1024 * 1024)
            fo.flush()
            os.fsync(fo.fileno())
        digest = sha(source)
        assert sha(stage) == digest
        assert identity() == disk
        os.replace(stage, target)
        assert sha(target) == digest
        records.append(dict(file=str(rel), bytes=target.stat().st_size, sha256=digest, priorSHA256=oldhash))

    for name, size, digest in entries:
        if name in {"GMarket.exe", "AzeraMusic.exe"}:
            continue
        assert (SETUP / name).stat().st_size == size and sha(SETUP / name) == digest
    for row in records:
        assert sha(USB / row["file"]) == row["sha256"]
    assert identity() == disk

    report = dict(
        passed=True,
        usbDrive="E:",
        version="2.0.34",
        backup=str(backup),
        files=records,
        readbackSHA256Verified=True,
        existingInstallerAndOtherCompanionsUnchanged=True,
        physicalCarTested=False,
    )
    (backup / "staging-validation.json").write_text(json.dumps(report, indent=2) + "\n")
    (local / "staging-validation.json").write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()

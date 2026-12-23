"""Build WinCE-ready Decades Radio station broadcasts and stage them for USB.

Takes raw clips downloaded by fetch_decades.py, normalizes volume, stitches
multi-tape stations with a brief vintage FM static transition, encodes each
station as a single constant-bitrate (CBR) MP3 for instant seeking on the
Azera head unit (OMAP3530 / Windows CE), and writes Decades/catalog.txt.

Usage:
  python build_decades_usb.py                           # build all downloaded stations
  python build_decades_usb.py --region US JP IT         # filter by region
  python build_decades_usb.py --bitrate 96              # smaller USB footprint
  python build_decades_usb.py --usb E:                  # stage + SHA-256 verify to USB
"""
from pathlib import Path
import argparse, hashlib, json, os, re, shutil, subprocess, sys, tempfile

HERE = Path(__file__).resolve().parent
DEFAULT_SOURCES = HERE / "sources.json"
DEFAULT_RAW = HERE / "raw"
DEFAULT_STAGE = HERE / "staged" / "Decades"
AUDIO_EXTS = {".mp3", ".m4a", ".opus", ".webm", ".ogg", ".wav", ".flac", ".aac"}


def sha256_file(path):
    h = hashlib.sha256()
    with Path(path).open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def ascii_clean(text, max_len=64):
    """Sanitize display text for WinCE BMP/ASCII catalog lines (no pipes/newlines)."""
    s = re.sub(r"[\r\n|]+", " ", str(text)).strip()
    return s[:max_len]


def safe_id(text):
    s = re.sub(r"[^a-z0-9_-]+", "-", text.lower()).strip("-")
    if not s:
        raise ValueError(f"Invalid station id: {text!r}")
    return s


def probe_duration_ms(path):
    """Measure exact audio duration in milliseconds via ffprobe (fallback: ffmpeg)."""
    if shutil.which("ffprobe"):
        r = subprocess.run(
            ["ffprobe", "-v", "error", "-show_entries", "format=duration",
             "-of", "default=noprint_wrappers=1:nokey=1", str(path)],
            capture_output=True, text=True, check=True,
        )
        val = r.stdout.strip()
        if val and val != "N/A":
            return int(round(float(val) * 1000.0))
    r = subprocess.run(["ffmpeg", "-hide_banner", "-i", str(path)], capture_output=True, text=True)
    m = re.search(r"Duration:\s*(\d+):(\d+):(\d+(?:\.\d+)?)", r.stderr)
    if not m:
        raise RuntimeError(f"Could not determine duration of {path}")
    secs = int(m.group(1)) * 3600 + int(m.group(2)) * 60 + float(m.group(3))
    return int(round(secs * 1000.0))


def generate_fm_static(out_mp3, duration_sec, bitrate_kbps=128, sample_rate=44100):
    """Synthesize a gentle bandpass-filtered vintage FM tuning static burst."""
    fade_out = max(0.05, duration_sec - 0.12)
    af = (
        f"bandpass=f=1800:width_type=h:w=2600,"
        f"volume=0.14,"
        f"afade=t=in:st=0:d=0.08,"
        f"afade=t=out:st={fade_out:.3f}:d=0.12"
    )
    cmd = [
        "ffmpeg", "-y", "-hide_banner", "-loglevel", "error",
        "-f", "lavfi", "-i", f"anoisesrc=color=pink:r={sample_rate}:d={duration_sec:.3f}",
        "-af", af,
        "-ar", str(sample_rate), "-ac", "2",
        "-c:a", "libmp3lame", "-b:a", f"{bitrate_kbps}k",
        "-minrate", f"{bitrate_kbps}k", "-maxrate", f"{bitrate_kbps}k",
        "-bufsize", f"{bitrate_kbps}k",
        "-id3v2_version", "3",
        str(out_mp3),
    ]
    subprocess.run(cmd, check=True)


def transcode_clip(src_path, dst_mp3, bitrate_kbps, sample_rate, normalize, max_sec=None):
    """Encode one clip to WinCE-friendly CBR MP3 (44.1 kHz stereo, fixed-point friendly)."""
    cmd = ["ffmpeg", "-y", "-hide_banner", "-loglevel", "error", "-i", str(src_path)]
    if max_sec and max_sec > 0:
        cmd += ["-t", f"{max_sec:.3f}"]
    filters = []
    if normalize:
        filters.append("loudnorm=I=-16:TP=-1.5:LRA=11")
    if filters:
        cmd += ["-af", ",".join(filters)]
    cmd += [
        "-vn", "-map", "0:a:0",
        "-ar", str(sample_rate), "-ac", "2",
        "-c:a", "libmp3lame", "-compression_level", "7",
        "-b:a", f"{bitrate_kbps}k",
        "-minrate", f"{bitrate_kbps}k", "-maxrate", f"{bitrate_kbps}k",
        "-bufsize", f"{bitrate_kbps}k",
        "-id3v2_version", "3",
        str(dst_mp3),
    ]
    subprocess.run(cmd, check=True)


def concat_mp3s(parts, out_mp3, station_title, station_subtitle, decade):
    """Losslessly concatenate identically encoded CBR MP3 segments + write ID3 tags."""
    out_mp3.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile("w", suffix=".txt", delete=False, encoding="utf-8") as lst:
        for p in parts:
            escaped = str(p.resolve()).replace("'", "'\\''")
            lst.write(f"file '{escaped}'\n")
        list_path = Path(lst.name)
    try:
        cmd = [
            "ffmpeg", "-y", "-hide_banner", "-loglevel", "error",
            "-f", "concat", "-safe", "0", "-i", str(list_path),
            "-c", "copy",
            "-id3v2_version", "3",
            "-metadata", f"title={station_title}",
            "-metadata", f"artist={station_subtitle}",
            "-metadata", f"album=Decades {decade}",
            str(out_mp3),
        ]
        subprocess.run(cmd, check=True)
    finally:
        list_path.unlink(missing_ok=True)


def compute_segments(st, clips, total_dur_ms, static_sec):
    """Compute per-clip timestamp ranges + station/freq/location/date metadata."""
    srcs = st.get("sources") or []
    gap_ms = int(round(static_sec * 1000)) if len(clips) > 1 and static_sec > 0 else 0
    segs = []
    pos = 0
    for idx, clip in enumerate(clips):
        dur = probe_duration_ms(clip)
        src_idx = idx
        try:
            prefix = int(clip.name.split("_", 1)[0]) - 1
            if 0 <= prefix < len(srcs):
                src_idx = prefix
        except ValueError:
            pass
        meta = srcs[src_idx] if src_idx < len(srcs) else {}
        station = ascii_clean(meta.get("station") or st.get("name", ""), 32)
        freq = ascii_clean(meta.get("freq") or "", 16)
        sf = f"{station} {freq}".strip() if freq and freq.lower() not in station.lower() else station
        location = ascii_clean(meta.get("location") or st.get("region_name", ""), 32)
        date_str = ascii_clean(meta.get("date") or st.get("subtitle", ""), 26)
        end = total_dur_ms if idx == len(clips) - 1 else min(total_dur_ms, pos + dur)
        segs.append(dict(start_ms=pos, end_ms=end, station_freq=sf, location=location, date=date_str))
        pos = end + gap_ms
    return segs


def build_station(st, raw_dir, stage_dir, cfg, force=False, max_minutes=None):
    sid = safe_id(st["id"])
    decade = re.sub(r"[^A-Za-z0-9]+", "", st["decade"])
    region = re.sub(r"[^A-Za-z0-9]+", "", st["region_code"]).upper()
    sdir = raw_dir / st["id"]
    clips = sorted(
        p for p in (sdir.iterdir() if sdir.is_dir() else [])
        if p.is_file() and p.suffix.lower() in AUDIO_EXTS and p.stat().st_size > 1024
    )
    if not clips:
        return None

    rel_path = Path(decade) / region / f"{sid}.mp3"
    out_mp3 = stage_dir / rel_path
    static_sec = st.get("stitch_static_sec", cfg["stitch_static_sec"])
    if out_mp3.is_file() and not force:
        dur_ms = probe_duration_ms(out_mp3)
        segs = compute_segments(st, clips, dur_ms, static_sec)
        print(f"  [up-to-date] {rel_path.as_posix()} ({dur_ms / 60000:.1f} min, {out_mp3.stat().st_size / 1048576:.1f} MB)")
        return dict(st, rel_path=str(rel_path).replace("/", "\\"), duration_ms=dur_ms, bytes=out_mp3.stat().st_size, segments=segs)

    bitrate = cfg["bitrate_kbps"]
    sr = cfg["sample_rate"]
    normalize = cfg["normalize_loudness"]
    remaining_sec = max_minutes * 60.0 if max_minutes else None

    print(f"  [build] {sid}: {len(clips)} clip(s) -> {rel_path.as_posix()} ({bitrate} kbps CBR)")
    with tempfile.TemporaryDirectory(prefix=f"decades_{sid}_") as td:
        tmp = Path(td)
        encoded = []
        static_file = None
        if len(clips) > 1 and static_sec > 0:
            static_file = tmp / "static.mp3"
            generate_fm_static(static_file, static_sec, bitrate_kbps=bitrate, sample_rate=sr)

        for idx, clip in enumerate(clips):
            if remaining_sec is not None and remaining_sec < 10.0:
                break
            part = tmp / f"part_{idx:02d}.mp3"
            print(f"    encoding {clip.name} ...", flush=True)
            transcode_clip(clip, part, bitrate, sr, normalize, max_sec=remaining_sec)
            if encoded and static_file:
                encoded.append(static_file)
            encoded.append(part)
            if remaining_sec is not None:
                remaining_sec -= probe_duration_ms(part) / 1000.0

        concat_mp3s(encoded, out_mp3, ascii_clean(st["name"]), ascii_clean(st["subtitle"]), decade)

    dur_ms = probe_duration_ms(out_mp3)
    segs = compute_segments(st, clips, dur_ms, static_sec)
    print(f"    -> ready: {dur_ms / 60000:.1f} min, {out_mp3.stat().st_size / 1048576:.1f} MB")
    return dict(st, rel_path=str(rel_path).replace("/", "\\"), duration_ms=dur_ms, bytes=out_mp3.stat().st_size, segments=segs)


def write_catalog(stage_dir, built):
    lines = [
        "# Azera Decades Radio Catalog v1",
        "# decade|region_code|region_name|station_id|station_name|subtitle|duration_ms|rel_path",
        "# SEG|station_id|start_ms|end_ms|station_freq|location|date",
    ]
    for b in built:
        row = "|".join([
            ascii_clean(b["decade"], 12),
            ascii_clean(b["region_code"], 8).upper(),
            ascii_clean(b["region_name"], 32),
            safe_id(b["id"]),
            ascii_clean(b["name"], 44),
            ascii_clean(b["subtitle"], 44),
            str(int(b["duration_ms"])),
            b["rel_path"],
        ])
        lines.append(row)
        for seg in b.get("segments") or []:
            lines.append("|".join([
                "SEG",
                safe_id(b["id"]),
                str(int(seg["start_ms"])),
                str(int(seg["end_ms"])),
                ascii_clean(seg["station_freq"], 38),
                ascii_clean(seg["location"], 34),
                ascii_clean(seg["date"], 26),
            ]))
    (stage_dir / "catalog.txt").write_bytes(("\r\n".join(lines) + "\r\n").encode("utf-8"))
    (stage_dir / "catalog.json").write_text(json.dumps(built, indent=2) + "\n", encoding="utf-8")


def verify_usb_drive(drive_root, allow_any=False):
    root = Path(drive_root)
    if not root.exists():
        raise RuntimeError(f"Destination does not exist: {root}")
    if allow_any or os.name != "nt":
        return
    letter = root.drive.rstrip(":\\").upper()
    if not letter or letter in {"C", "D"}:
        raise RuntimeError(f"Refusing to write directly to system/workspace drive {root}; pass a USB drive letter like E: (or --allow-any-dest).")
    r = subprocess.run(
        ["powershell", "-NoProfile", "-Command",
         f"Get-Partition -DriveLetter {letter} | Get-Disk | Select-Object BusType,IsBoot,IsSystem,FriendlyName | ConvertTo-Json -Compress"],
        capture_output=True, text=True, check=True,
    )
    info = json.loads(r.stdout)
    if info.get("IsBoot") or info.get("IsSystem") or info.get("BusType") != "USB":
        raise RuntimeError(f"Drive {letter}: is not a non-system USB disk: {info}")
    print(f"Verified USB target {letter}: ({info.get('FriendlyName')})")


def copy_to_usb(stage_dir, usb_root, allow_any=False):
    verify_usb_drive(usb_root, allow_any=allow_any)
    dst_root = Path(usb_root) / "Decades"
    dst_root.mkdir(parents=True, exist_ok=True)
    files = sorted(p for p in stage_dir.rglob("*") if p.is_file())
    print(f"\nStaging {len(files)} file(s) to {dst_root} with SHA-256 readback...")
    for src in files:
        rel = src.relative_to(stage_dir)
        dst = dst_root / rel
        dst.parent.mkdir(parents=True, exist_ok=True)
        src_hash = sha256_file(src)
        if dst.is_file() and dst.stat().st_size == src.stat().st_size and sha256_file(dst) == src_hash:
            print(f"  [same]     {rel.as_posix()}")
            continue
        tmp = dst.with_name(dst.name + ".decstage")
        with src.open("rb") as fi, tmp.open("wb") as fo:
            shutil.copyfileobj(fi, fo, 1024 * 1024)
            fo.flush()
            os.fsync(fo.fileno())
        if sha256_file(tmp) != src_hash:
            tmp.unlink(missing_ok=True)
            raise RuntimeError(f"SHA-256 readback mismatch on {dst}")
        os.replace(tmp, dst)
        print(f"  [verified] {rel.as_posix()} ({dst.stat().st_size / 1048576:.1f} MB)")
    print(f"USB staging complete: {dst_root}")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--sources", type=Path, default=DEFAULT_SOURCES)
    p.add_argument("--raw-dir", type=Path, default=DEFAULT_RAW)
    p.add_argument("--out", type=Path, default=DEFAULT_STAGE, help="Staged Decades folder")
    p.add_argument("--decade", nargs="+", help="Filter decades (e.g. 80s)")
    p.add_argument("--region", nargs="+", help="Filter region codes (e.g. US JP IT)")
    p.add_argument("--station", nargs="+", help="Filter station IDs")
    p.add_argument("--bitrate", type=int, help="CBR MP3 bitrate kbps (default from sources.json: 128)")
    p.add_argument("--no-normalize", action="store_true", help="Skip loudness normalization (faster)")
    p.add_argument("--no-static", action="store_true", help="Disable static transitions between stitched tapes")
    p.add_argument("--max-minutes", type=float, help="Optional cap per station in minutes")
    p.add_argument("--force", action="store_true", help="Rebuild station MP3s even if already staged")
    p.add_argument("--usb", help="Optional USB drive root (e.g. E:\\) to copy Decades\\ onto with SHA-256 verify")
    p.add_argument("--allow-any-dest", action="store_true", help="Allow --usb to target a non-USB folder (for testing)")
    args = p.parse_args()
    sys.stdout.reconfigure(errors="replace")

    if not shutil.which("ffmpeg"):
        print("ERROR: ffmpeg is not on PATH.", file=sys.stderr)
        return 1

    catalog = json.loads(args.sources.read_text(encoding="utf-8"))
    cfg = dict(catalog.get("defaults", {}))
    if args.bitrate:
        cfg["bitrate_kbps"] = args.bitrate
    if args.no_normalize:
        cfg["normalize_loudness"] = False
    if args.no_static:
        cfg["stitch_static_sec"] = 0.0

    dec_set = {d.lower() for d in (args.decade or [])}
    reg_set = {r.upper() for r in (args.region or [])}
    sta_set = {s.lower() for s in (args.station or [])}

    args.out.mkdir(parents=True, exist_ok=True)
    tune_static = args.out / "tune-static.mp3"
    if not tune_static.is_file() or args.force:
        generate_fm_static(tune_static, 0.35, bitrate_kbps=cfg["bitrate_kbps"], sample_rate=cfg["sample_rate"])

    built = []
    skipped = []
    for st in catalog["stations"]:
        if dec_set and st["decade"].lower() not in dec_set:
            continue
        if reg_set and st["region_code"].upper() not in reg_set:
            continue
        if sta_set and st["id"].lower() not in sta_set:
            continue
        res = build_station(st, args.raw_dir, args.out, cfg, force=args.force, max_minutes=args.max_minutes)
        if res:
            built.append(res)
        else:
            skipped.append(st["id"])

    if not built:
        print("No downloaded raw clips found. Run fetch_decades.py first.")
        return 1

    write_catalog(args.out, built)
    total_ms = sum(b["duration_ms"] for b in built)
    total_mb = sum(b["bytes"] for b in built) / 1048576.0
    print(f"\nWrote {args.out / 'catalog.txt'} ({len(built)} station(s), {total_ms / 3600000:.2f} hours, {total_mb:.1f} MB)")
    if skipped:
        print(f"Skipped {len(skipped)} station(s) with no raw clips yet: {', '.join(skipped)}")

    if args.usb:
        copy_to_usb(args.out, args.usb, allow_any=args.allow_any_dest)
    return 0


if __name__ == "__main__":
    sys.exit(main())

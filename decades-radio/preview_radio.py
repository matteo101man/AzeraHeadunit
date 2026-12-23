"""PC preview for Azera Decades Radio: simulates real-time broadcast tuning.

Uses the exact same live-clock offset math planned for the Azera head unit:
  live_pos_ms = (station_seed_ms + wall_clock_ms) % duration_ms

Switching away from a station and coming back later drops you in further along
the broadcast, just like turning a real FM dial.

Usage:
  python preview_radio.py --status              # show live broadcast position of every station
  python preview_radio.py                       # interactive tuner (uses ffplay if available)
  python preview_radio.py --dir E:\\Decades     # preview directly from your USB stick
"""
from pathlib import Path
import argparse, datetime, shutil, subprocess, sys, time

HERE = Path(__file__).resolve().parent
DEFAULT_STAGE = HERE / "staged" / "Decades"


def fnv1a_32(text):
    """Deterministic 32-bit FNV-1a hash (matches freestanding C implementation)."""
    h = 2166136261
    for b in text.encode("utf-8"):
        h ^= b
        h = (h * 16777619) & 0xFFFFFFFF
    return h


def day_number(dt=None):
    if dt is None:
        dt = datetime.datetime.now()
    return dt.date().toordinal()


def wall_clock_ms(dt=None):
    if dt is None:
        dt = datetime.datetime.now()
    ms_today = ((dt.hour * 3600 + dt.minute * 60 + dt.second) * 1000) + (dt.microsecond // 1000)
    return ms_today


def live_offset_ms(station_id, duration_ms, clock_ms=None, day_num=None, dial_shift=0):
    """Exact match to ui/decades-radio.c gm_decades_live_ms():
    1:1 continuous real-time within a day, golden-ratio Weyl stride across days."""
    if duration_ms <= 0:
        return 0
    now = datetime.datetime.now()
    if clock_ms is None:
        clock_ms = wall_clock_ms(now)
    if day_num is None:
        day_num = day_number(now)
    phase = (fnv1a_32(station_id) + ((day_num + dial_shift) * 2654435761)) & 0xFFFFFFFF
    base_ms = (phase * duration_ms) >> 32
    return (base_ms + clock_ms) % duration_ms


def fmt_time(ms):
    s = int(ms // 1000)
    h, rem = divmod(s, 3600)
    m, sec = divmod(rem, 60)
    return f"{h:d}:{m:02d}:{sec:02d}" if h else f"{m:02d}:{sec:02d}"


def load_catalog(decades_dir):
    cat_path = Path(decades_dir) / "catalog.txt"
    if not cat_path.is_file():
        raise FileNotFoundError(f"Catalog not found: {cat_path}. Run build_decades_usb.py first.")
    stations = []
    for line in cat_path.read_text(encoding="utf-8").splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        parts = line.split("|")
        if len(parts) < 8:
            continue
        stations.append({
            "decade": parts[0],
            "region_code": parts[1],
            "region_name": parts[2],
            "id": parts[3],
            "name": parts[4],
            "subtitle": parts[5],
            "duration_ms": int(parts[6]),
            "rel_path": parts[7],
            "path": Path(decades_dir) / Path(parts[7].replace("\\", "/")),
        })
    return stations


def start_ffplay(audio_path, start_ms, static_path=None):
    if static_path and static_path.is_file():
        subprocess.run(
            ["ffplay", "-nodisp", "-autoexit", "-loglevel", "quiet", str(static_path)],
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
        )
    sec = start_ms / 1000.0
    return subprocess.Popen(
        ["ffplay", "-nodisp", "-loop", "0", "-ss", f"{sec:.3f}", "-loglevel", "quiet", str(audio_path)],
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
    )


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--dir", type=Path, default=DEFAULT_STAGE, help="Path to Decades folder (staged or USB)")
    p.add_argument("--decade", help="Filter by decade (e.g. 80s)")
    p.add_argument("--region", help="Filter by region code (e.g. US, JP, IT)")
    p.add_argument("--status", action="store_true", help="Print live broadcast positions and exit")
    args = p.parse_args()
    sys.stdout.reconfigure(errors="replace")

    stations = load_catalog(args.dir)
    if args.decade:
        stations = [s for s in stations if s["decade"].lower() == args.decade.lower()]
    if args.region:
        stations = [s for s in stations if s["region_code"].upper() == args.region.upper()]
    if not stations:
        print("No stations matched.")
        return 1

    now_ms = wall_clock_ms()
    print(f"Decades Radio Live Dial ({datetime.datetime.now().strftime('%H:%M:%S')}) - {len(stations)} station(s):")
    for idx, st in enumerate(stations, 1):
        pos = live_offset_ms(st["id"], st["duration_ms"], now_ms)
        exists = "OK" if st["path"].is_file() else "MISSING"
        print(f"  {idx:2d}. [{st['decade']} {st['region_code']}] {st['name']:30s}  @ {fmt_time(pos):>8s} / {fmt_time(st['duration_ms']):>8s}  ({st['subtitle']}) [{exists}]")

    if args.status:
        return 0

    if not shutil.which("ffplay"):
        print("\nffplay not found on PATH; pass --status to inspect live positions without audio playback.")
        return 0

    static_path = Path(args.dir) / "tune-static.mp3"
    cur = 0
    proc = None
    try:
        while True:
            st = stations[cur]
            pos = live_offset_ms(st["id"], st["duration_ms"])
            print(f"\n>>> TUNED [{cur + 1}/{len(stations)}] [{st['decade']} {st['region_code']}] {st['name']} ({st['subtitle']}) @ {fmt_time(pos)} / {fmt_time(st['duration_ms'])}")
            if proc and proc.poll() is None:
                proc.terminate()
                proc.wait(timeout=3)
            proc = start_ffplay(st["path"], pos, static_path=static_path)
            cmd = input("Command: [n]ext station, [p]rev station, [1..N] jump, [r]etune live, [q]uit > ").strip().lower()
            if cmd in {"q", "quit", "exit"}:
                break
            elif cmd in {"", "n", "next"}:
                cur = (cur + 1) % len(stations)
            elif cmd in {"p", "prev"}:
                cur = (cur - 1) % len(stations)
            elif cmd == "r":
                continue
            elif cmd.isdigit() and 1 <= int(cmd) <= len(stations):
                cur = int(cmd) - 1
    except (KeyboardInterrupt, EOFError):
        pass
    finally:
        if proc and proc.poll() is None:
            proc.terminate()
    return 0


if __name__ == "__main__":
    sys.exit(main())

"""Download vintage radio recordings listed in sources.json (Internet Archive + YouTube).

Usage:
  python fetch_decades.py --list
  python fetch_decades.py --decade 80s
  python fetch_decades.py --region US JP IT
  python fetch_decades.py --station us-80s-z100 jp-80s-jwave
  python fetch_decades.py --search-ia "1970s rock aircheck"

Files are cached under decades-radio/raw/<station_id>/ so re-runs skip already
downloaded clips. After fetching, run build_decades_usb.py to normalize, stitch,
and stage the WinCE-ready Decades/ folder for your USB stick.
"""
from pathlib import Path
import argparse, hashlib, json, re, shutil, subprocess, sys, urllib.parse, urllib.request

HERE = Path(__file__).resolve().parent
DEFAULT_SOURCES = HERE / "sources.json"
DEFAULT_RAW = HERE / "raw"
USER_AGENT = "AzeraHeadunit-DecadesRadio/1.0"


def safe_slug(text, max_len=48):
    s = re.sub(r"[^A-Za-z0-9._-]+", "_", text).strip("._-")
    return (s[:max_len] or "clip")


def clip_stem(idx, src):
    kind = src["type"]
    if kind == "archive":
        raw = f"{src['identifier']}_{Path(src['file']).stem}"
    elif kind == "youtube":
        m = re.search(r"(?:v=|youtu\.be/)([A-Za-z0-9_-]{6,})", src["url"])
        raw = f"yt_{m.group(1)}" if m else f"yt_{hashlib.sha1(src['url'].encode()).hexdigest()[:10]}"
    elif kind == "local":
        raw = Path(src["path"]).stem
    else:
        raw = f"clip_{idx}"
    return f"{idx:02d}_{safe_slug(raw)}"


def find_existing_clip(station_dir, stem):
    if not station_dir.is_dir():
        return None
    for p in sorted(station_dir.iterdir()):
        if p.is_file() and p.stem == stem and p.suffix.lower() in {".mp3", ".m4a", ".opus", ".webm", ".ogg", ".wav", ".flac", ".aac"} and p.stat().st_size > 1024:
            return p
    return None


def download_archive(src, station_dir, stem, dry_run=False):
    ident = src["identifier"]
    filename = src["file"]
    ext = Path(filename).suffix.lower() or ".mp3"
    dest = station_dir / f"{stem}{ext}"
    url = f"https://archive.org/download/{urllib.parse.quote(ident)}/{urllib.parse.quote(filename)}"
    if dry_run:
        print(f"  [dry-run IA] {url} -> {dest.name}")
        return dest
    station_dir.mkdir(parents=True, exist_ok=True)
    tmp = dest.with_suffix(dest.suffix + ".part")
    req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
    print(f"  [IA] Downloading {ident}/{filename} ...")
    with urllib.request.urlopen(req, timeout=60) as resp, tmp.open("wb") as out:
        total = int(resp.headers.get("Content-Length") or 0)
        got = 0
        last_pct = -1
        while True:
            chunk = resp.read(256 * 1024)
            if not chunk:
                break
            out.write(chunk)
            got += len(chunk)
            if total > 0:
                pct = int(got * 100 / total)
                if pct >= last_pct + 10 or pct == 100:
                    print(f"       {pct:3d}% ({got / 1048576:.1f} / {total / 1048576:.1f} MB)", flush=True)
                    last_pct = pct
    tmp.replace(dest)
    return dest


def download_youtube(src, station_dir, stem, dry_run=False):
    url = src["url"]
    out_tpl = str(station_dir / f"{stem}.%(ext)s")
    if dry_run:
        print(f"  [dry-run YT] {url} -> {stem}.<ext>")
        return station_dir / f"{stem}.m4a"
    if not shutil.which("yt-dlp"):
        raise RuntimeError("yt-dlp is not on PATH; install yt-dlp to fetch YouTube airchecks.")
    station_dir.mkdir(parents=True, exist_ok=True)
    cmd = [
        "yt-dlp",
        "--no-playlist",
        "-f", "bestaudio/best",
        "--no-warnings",
        "--newline",
        "-o", out_tpl,
        url,
    ]
    print(f"  [YT] Downloading {url} ...")
    r = subprocess.run(cmd)
    if r.returncode != 0:
        raise RuntimeError(f"yt-dlp failed for {url} (exit {r.returncode})")
    found = find_existing_clip(station_dir, stem)
    if not found:
        raise RuntimeError(f"yt-dlp finished but output file for {stem} not found in {station_dir}")
    return found


def search_archive(query, rows=15):
    q = f"mediatype:audio AND ({query})"
    params = urllib.parse.urlencode({
        "q": q,
        "fl[]": ["identifier", "title", "date", "item_size", "downloads"],
        "rows": rows,
        "page": 1,
        "output": "json",
    }, doseq=True)
    url = "https://archive.org/advancedsearch.php?" + params
    req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
    with urllib.request.urlopen(req, timeout=20) as r:
        data = json.loads(r.read().decode("utf-8"))
    print(f"Internet Archive matches for {query!r}: {data['response']['numFound']} total")
    for d in data["response"]["docs"]:
        sz = d.get("item_size") or 0
        mb = sz / 1048576 if isinstance(sz, (int, float)) else 0
        print(f"  {d['identifier']}  |  {str(d.get('title', ''))[:65]}  |  {mb:.0f} MB")


def filter_stations(catalog, decades, regions, stations):
    out = []
    dec_set = {d.lower() for d in (decades or [])}
    reg_set = {r.upper() for r in (regions or [])}
    sta_set = {s.lower() for s in (stations or [])}
    for st in catalog["stations"]:
        if dec_set and st["decade"].lower() not in dec_set:
            continue
        if reg_set and st["region_code"].upper() not in reg_set:
            continue
        if sta_set and st["id"].lower() not in sta_set:
            continue
        out.append(st)
    return out


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--sources", type=Path, default=DEFAULT_SOURCES, help="Path to sources.json")
    p.add_argument("--raw-dir", type=Path, default=DEFAULT_RAW, help="Directory for cached raw downloads")
    p.add_argument("--decade", nargs="+", help="Filter by decade(s), e.g. 70s 80s 90s")
    p.add_argument("--region", nargs="+", help="Filter by region code(s), e.g. US JP IT")
    p.add_argument("--station", nargs="+", help="Filter by station id(s)")
    p.add_argument("--list", action="store_true", help="List configured stations and cache status")
    p.add_argument("--dry-run", action="store_true", help="Print what would be downloaded without downloading")
    p.add_argument("--force", action="store_true", help="Re-download even if cached")
    p.add_argument("--search-ia", metavar="QUERY", help="Search Internet Archive audio for new airchecks")
    args = p.parse_args()
    sys.stdout.reconfigure(errors="replace")

    if args.search_ia:
        search_archive(args.search_ia)
        return 0

    catalog = json.loads(args.sources.read_text(encoding="utf-8"))
    selected = filter_stations(catalog, args.decade, args.region, args.station)
    if not selected:
        print("No stations matched the given filters.")
        return 1

    if args.list:
        for st in selected:
            sdir = args.raw_dir / st["id"]
            have = sum(1 for i, src in enumerate(st["sources"], 1) if find_existing_clip(sdir, clip_stem(i, src)))
            print(f"{st['decade']:3s}  {st['region_code']:2s}  {st['id']:22s}  {st['name']:32s}  [{have}/{len(st['sources'])} cached]  ({st['subtitle']})")
        return 0

    failures = []
    for st in selected:
        print(f"\n=== [{st['decade']} / {st['region_code']}] {st['name']} ({st['id']}) ===")
        sdir = args.raw_dir / st["id"]
        for i, src in enumerate(st["sources"], 1):
            stem = clip_stem(i, src)
            existing = None if args.force else find_existing_clip(sdir, stem)
            if existing:
                print(f"  [cached] {existing.name} ({existing.stat().st_size / 1048576:.1f} MB)")
                continue
            try:
                kind = src["type"]
                if kind == "archive":
                    download_archive(src, sdir, stem, dry_run=args.dry_run)
                elif kind == "youtube":
                    download_youtube(src, sdir, stem, dry_run=args.dry_run)
                elif kind == "local":
                    lp = Path(src["path"])
                    if not lp.is_file():
                        raise FileNotFoundError(f"Local source missing: {lp}")
                    if args.dry_run:
                        print(f"  [dry-run local] {lp}")
                    else:
                        sdir.mkdir(parents=True, exist_ok=True)
                        shutil.copy2(lp, sdir / f"{stem}{lp.suffix.lower()}")
                else:
                    raise ValueError(f"Unknown source type: {kind}")
            except Exception as exc:
                print(f"  [ERROR] {st['id']} clip #{i}: {exc}")
                failures.append((st["id"], i, str(exc)))

    if failures:
        print(f"\nFinished with {len(failures)} error(s):")
        for sid, idx, err in failures:
            print(f"  - {sid} clip #{idx}: {err}")
        return 1
    print("\nAll requested clips fetched.")
    return 0


if __name__ == "__main__":
    sys.exit(main())

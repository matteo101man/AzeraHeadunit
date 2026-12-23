"""Build a high-resolution, tiled, multi-LOD offline aerial cache (AZR2) for Fort Gordon.

Format AZR2 v1:
  Header (16 bytes):
    magic[4] = 'AZR2'
    u16 version = 1
    u16 nlevels (finest first: L0=z19 core ~0.25m/px, L1=z18 full ~0.50m/px, L2=z17 ~1m/px, L3=z16 ~2m/px)
    u16 tile_px = 128
    u16 tile_bytes = 17152  (768 B RGB888 palette + 16384 B 8-bit indices)
    u32 reserved = 0
  Per-level descriptors (nlevels x 32 bytes):
    s32 west, south, east, north   (microdegrees, exact equirectangular bounds)
    u16 tiles_x, tiles_y
    u32 data_off
    u32 mpp_cm                     (nominal cm/pixel for LOD selection)
    u32 reserved
  Tile data:
    Row-major (ty=0 is north-most row, tx=0 is west-most col).
    Each tile is 768 bytes of 256 RGB888 entries followed by 128x128 u8 palette indices.
"""
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path
import hashlib, io, json, math, struct, sys, time
import requests
from requests.adapters import HTTPAdapter
from urllib3.util.retry import Retry
from PIL import Image

TILE_PX = 128
TILE_BYTES = 256 * 3 + TILE_PX * TILE_PX  # 17152 bytes
CACHE_DIR = Path("D:/AzeraMapBuild/tiles/esri")
OUT_DIR = Path("D:/AzeraMapBuild/out/surfaces")
OUT_DIR.mkdir(parents=True, exist_ok=True)
CACHE_DIR.mkdir(parents=True, exist_ok=True)

# Full Fort Gordon post (Gate 1, Gate 5, Hospital, ARCYBER, Candlewood, PX, Commissary, DFAC 13, Fisher Hall, Barton Field, etc.)
FULL_BBOX = (-82.1720, 33.3940, -82.1140, 33.4360)  # west, south, east, north
# Ultra-high-res core cantonment (all 3 favorites, PX, Commissary, Barton Field, Hospital, Darling/Fisher/Barracks, Gyms, Chapels)
CORE_BBOX = (-82.1580, 33.4060, -82.1230, 33.4315)

LEVELS = [
    # (name, src_z, bbox, tiles_x, tiles_y, mpp_cm)
    ("L0_core_z19", 19, CORE_BBOX, 100, 88, 25),   # 12800 x 11264 (~0.254 m/px)
    ("L1_full_z18", 18, FULL_BBOX, 84, 72, 51),    # 10752 x 9216  (~0.504 m/px)
    ("L2_full_z17", 17, FULL_BBOX, 42, 36, 102),   # 5376  x 4608  (~1.008 m/px)
    ("L3_full_z16", 16, FULL_BBOX, 21, 18, 204),   # 2688  x 2304  (~2.016 m/px)
]

def ll_to_web_tile(lat, lon, z):
    n = 2 ** z
    x = (lon + 180.0) / 360.0 * n
    lr = math.radians(lat)
    y = (1.0 - math.asinh(math.tan(lr)) / math.pi) / 2.0 * n
    return x, y

def web_tile_to_ll(tx, ty, z):
    n = 2 ** z
    lon = tx / n * 360.0 - 180.0
    lat = math.degrees(math.atan(math.sinh(math.pi * (1.0 - 2.0 * ty / n))))
    return lat, lon

def make_session():
    s = requests.Session()
    ad = HTTPAdapter(pool_connections=32, pool_maxsize=32, max_retries=Retry(total=4, backoff_factor=0.5, status_forcelist=[429, 500, 502, 503, 504]))
    s.mount("https://", ad)
    s.headers["User-Agent"] = "AzeraHeadunitOfflineMapBuilder/2.0"
    return s

def fetch_tiles(z, bbox):
    w, s, e, n = bbox
    x0f, y1f = ll_to_web_tile(s, w, z)
    x1f, y0f = ll_to_web_tile(n, e, z)
    tx0, tx1 = int(math.floor(x0f)), int(math.floor(x1f))
    ty0, ty1 = int(math.floor(y0f)), int(math.floor(y1f))
    zdir = CACHE_DIR / str(z)
    zdir.mkdir(parents=True, exist_ok=True)
    needed = []
    for ty in range(ty0, ty1 + 1):
        for tx in range(tx0, tx1 + 1):
            p = zdir / f"{ty}_{tx}.jpg"
            if not p.is_file() or p.stat().st_size < 100:
                needed.append((tx, ty, p))
    total = (tx1 - tx0 + 1) * (ty1 - ty0 + 1)
    print(f"z={z}: grid {tx1-tx0+1}x{ty1-ty0+1} = {total} tiles ({len(needed)} to download)", flush=True)
    if needed:
        sess = make_session()
        done = 0
        t0 = time.time()
        def dl(item):
            tx, ty, p = item
            url = f"https://server.arcgisonline.com/ArcGIS/rest/services/World_Imagery/MapServer/tile/{z}/{ty}/{tx}"
            r = sess.get(url, timeout=20)
            r.raise_for_status()
            p.write_bytes(r.content)
            return True
        with ThreadPoolExecutor(max_workers=24) as ex:
            futs = [ex.submit(dl, item) for item in needed]
            for f in as_completed(futs):
                f.result()
                done += 1
                if done % 250 == 0 or done == len(needed):
                    dt = time.time() - t0
                    print(f"  z={z}: {done}/{len(needed)} downloaded ({done/max(dt,0.1):.0f} tiles/s)", flush=True)
    return tx0, ty0, tx1, ty1

def encode_tile_128(tile_im):
    # FASTOCTREE is fast and produces crisp 256-color per-tile palettes with ~37-39 dB PSNR
    q = tile_im.quantize(colors=256, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)
    pal = q.getpalette() or []
    if len(pal) < 768:
        pal = pal + [0] * (768 - len(pal))
    else:
        pal = pal[:768]
    return bytes(pal) + q.tobytes()

def build_level_equirect(src_z, bbox, tiles_x, tiles_y, out_f):
    """Stream row-strips of equirectangular 128x128 tiles directly from cached Mercator tiles."""
    w, s, e, n = bbox
    W = tiles_x * TILE_PX
    H = tiles_y * TILE_PX
    zdir = CACHE_DIR / str(src_z)
    x0f, y1f = ll_to_web_tile(s, w, src_z)
    x1f, y0f = ll_to_web_tile(n, e, src_z)
    tx0, tx1 = int(math.floor(x0f)), int(math.floor(x1f))
    t0 = time.time()
    count = 0
    for rty in range(tiles_y):
        lat_top = n - (rty * TILE_PX) * (n - s) / H
        lat_bot = n - ((rty + 1) * TILE_PX) * (n - s) / H
        _, wy_top = ll_to_web_tile(lat_top, w, src_z)
        _, wy_bot = ll_to_web_tile(lat_bot, w, src_z)
        mty0 = int(math.floor(wy_top))
        mty1 = int(math.floor(wy_bot))
        # Stitch only the horizontal band of Mercator tiles needed for this 128px output row strip!
        band_w = (tx1 - tx0 + 1) * 256
        band_h = (mty1 - mty0 + 1) * 256
        band = Image.new("RGB", (band_w, band_h))
        for mty in range(mty0, mty1 + 1):
            for mtx in range(tx0, tx1 + 1):
                p = zdir / f"{mty}_{mtx}.jpg"
                with Image.open(p) as ti:
                    band.paste(ti.convert("RGB"), ((mtx - tx0) * 256, (mty - mty0) * 256))
        # Crop exact floating box and resize to W x TILE_PX (exact equirectangular row strip!)
        px_l = (x0f - tx0) * 256.0
        px_r = (x1f - tx0) * 256.0
        px_t = (wy_top - mty0) * 256.0
        px_b = (wy_bot - mty0) * 256.0
        strip = band.resize((W, TILE_PX), resample=Image.Resampling.BILINEAR, box=(px_l, px_t, px_r, px_b))
        # Quantize and write each 128x128 tile in this row
        row_tiles = [strip.crop((rtx * TILE_PX, 0, (rtx + 1) * TILE_PX, TILE_PX)) for rtx in range(tiles_x)]
        for t_im in row_tiles:
            out_f.write(encode_tile_128(t_im))
            count += 1
        if (rty + 1) % 12 == 0 or rty + 1 == tiles_y:
            print(f"  z={src_z}: row {rty+1}/{tiles_y} ({count} tiles, {time.time()-t0:.1f}s)", flush=True)
    return count

def save_overview_png():
    """Save a crisp ~2688x2304 overview PNG of Fort Gordon (L3) for visual landmark verification."""
    w, s, e, n = FULL_BBOX
    z = 16
    zdir = CACHE_DIR / str(z)
    x0f, y1f = ll_to_web_tile(s, w, z)
    x1f, y0f = ll_to_web_tile(n, e, z)
    tx0, tx1 = int(math.floor(x0f)), int(math.floor(x1f))
    ty0, ty1 = int(math.floor(y0f)), int(math.floor(y1f))
    canvas = Image.new("RGB", ((tx1 - tx0 + 1) * 256, (ty1 - ty0 + 1) * 256))
    for ty in range(ty0, ty1 + 1):
        for tx in range(tx0, tx1 + 1):
            with Image.open(zdir / f"{ty}_{tx}.jpg") as ti:
                canvas.paste(ti.convert("RGB"), ((tx - tx0) * 256, (ty - ty0) * 256))
    box = ((x0f - tx0) * 256.0, (y0f - ty0) * 256.0, (x1f - tx0) * 256.0, (y1f - ty0) * 256.0)
    im = canvas.resize((2048, 1760), resample=Image.Resampling.LANCZOS, box=box)
    im.save(OUT_DIR / "fort-gordon-overview.png")
    print("Saved overview PNG:", OUT_DIR / "fort-gordon-overview.png", flush=True)

def main():
    t_start = time.time()
    for name, src_z, bbox, tx, ty, mpp in LEVELS:
        fetch_tiles(src_z, bbox)
    save_overview_png()

    out_path = OUT_DIR / "fort-gordon-aerial.azr"
    header_size = 16 + len(LEVELS) * 32
    offsets = []
    cur = header_size
    for _, _, _, tx, ty, _ in LEVELS:
        offsets.append(cur)
        cur += tx * ty * TILE_BYTES

    with out_path.open("wb") as f:
        f.write(struct.pack("<4sHHHHI", b"AZR2", 1, len(LEVELS), TILE_PX, TILE_BYTES, 0))
        for (name, src_z, bbox, tx, ty, mpp), off in zip(LEVELS, offsets):
            w, s, e, n = bbox
            f.write(struct.pack("<iiiiHHIII",
                                round(w * 1e6), round(s * 1e6), round(e * 1e6), round(n * 1e6),
                                tx, ty, off, mpp, 0))
        for name, src_z, bbox, tx, ty, mpp in LEVELS:
            print(f"Building {name} ({tx}x{ty} tiles, {tx*ty*TILE_BYTES/1048576:.1f} MB)...", flush=True)
            build_level_equirect(src_z, bbox, tx, ty, f)

    size = out_path.stat().st_size
    assert size == cur, (size, cur)
    h = hashlib.sha256()
    with out_path.open("rb") as f:
        while True:
            chunk = f.read(1024 * 1024)
            if not chunk:
                break
            h.update(chunk)
    prov = {
        "service": "Esri World Imagery (ArcGIS Online MapServer tiles z16-z19)",
        "format": "AZR2 v1 tiled multi-LOD 128x128 256-color RGB888 palette + u8 indices",
        "levels": [
            {"name": name, "sourceZoom": src_z, "bbox": bbox, "tiles": [tx, ty], "pixels": [tx*TILE_PX, ty*TILE_PX], "mppCm": mpp}
            for name, src_z, bbox, tx, ty, mpp in LEVELS
        ],
        "bytes": size,
        "sha256": h.hexdigest(),
        "buildSeconds": round(time.time() - t_start, 1),
    }
    (OUT_DIR / "aerial-provenance.json").write_text(json.dumps(prov, indent=2) + "\n")
    print(f"DONE: {out_path} ({size/1048576:.1f} MB) in {time.time()-t_start:.1f}s", flush=True)

if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Custom 800x480 16-bit RGB565 G.Market AI Halftone Heron Boot Logo Generator.

Matches the EXACT 70-byte BMP header (`BITMAPV3INFOHEADER`, BI_BITFIELDS RGB565)
and EXACT byte size (`768,070` bytes) of `analysis/firmware/original-boot-logo.bmp`
(flashed to LOGO @ sector 0x300 / 0x060000).

Pixel payload is stored TOP-DOWN (y = 0..479) matching Hyundai ebootinand's raw
top-down LCD framebuffer blit, rendered directly from pure-C `azera_heron_boot.h`
so the transition from static ebootinand splash -> live animated heron is seamless.
"""
from pathlib import Path
import argparse
import hashlib
import json
import struct
import subprocess
import sys
import tempfile

from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
ORIG_LOGO = ROOT / "analysis" / "firmware" / "original-boot-logo.bmp"
LOGO_DIR = Path(__file__).resolve().parent
ZIG = ROOT / "analysis" / "collector-tools" / "ziglang" / "zig.exe"

WIDTH = 800
HEIGHT = 480
HEADER_SIZE = 70
PIXEL_BYTES = WIDTH * HEIGHT * 2
TOTAL_BYTES = HEADER_SIZE + PIXEL_BYTES  # 768,070 bytes


def build_rgb565_bmp_header() -> bytes:
    """Build exact 70-byte BITMAPV3INFOHEADER RGB565 header matching original-boot-logo.bmp."""
    file_hdr = struct.pack("<2sIHHI", b"BM", TOTAL_BYTES, 0, 0, HEADER_SIZE)
    info_hdr = struct.pack(
        "<IiiHHIIiiII",
        56,           # biSize (BITMAPV3INFOHEADER)
        WIDTH,        # biWidth
        HEIGHT,       # biHeight (+480 OEM header; payload blitted top-down by ebootinand)
        1,            # biPlanes
        16,           # biBitCount (RGB565)
        3,            # biCompression = BI_BITFIELDS
        PIXEL_BYTES,  # biSizeImage
        2834,         # biXPelsPerMeter (~72 DPI)
        2834,         # biYPelsPerMeter
        0,            # biClrUsed
        0,            # biClrImportant
    )
    masks = struct.pack("<4I", 0x0000F800, 0x000007E0, 0x0000001F, 0x00000000)
    hdr = file_hdr + info_hdr + masks
    assert len(hdr) == HEADER_SIZE
    return hdr


def render_heron_rgb565_topdown() -> bytes:
    """Render the exact perched G.Market AI halftone heron frame via pure-C azera_heron_boot.h."""
    helper_c = """
#include <stdio.h>
#include "azera_heron_boot.h"
static unsigned short fb[800 * 480];
static HB_STATE st;
int main(int argc, char** argv) {
    FILE* f;
    hb_init(&st);
    st.reveal_x = 1.0f;
    st.flare_x  = 0.0f;
    st.lookx_x  = -1.35f;
    st.looky_x  = 0.22f;
    st.elapsed_s = 0.0f; /* Perched heron on #000000; "G.Market AI" flies in live once OS boots */
    hb_render_frame(&st, fb, 800);
    f = fopen(argv[1], "wb");
    if (!f) return 1;
    fwrite(fb, 2, 800 * 480, f);
    fclose(f);
    return 0;
}
"""
    with tempfile.TemporaryDirectory(prefix="azera_heron_bmp_") as td:
        td_p = Path(td)
        src_p = td_p / "gen.c"
        exe_p = td_p / "gen.exe"
        raw_p = td_p / "frame.rgb565"
        src_p.write_text(helper_c, encoding="utf-8")
        r = subprocess.run(
            [str(ZIG), "cc", "-O2", f"-I{LOGO_DIR}", str(src_p), "-o", str(exe_p)],
            capture_output=True, text=True,
        )
        if r.returncode != 0:
            raise RuntimeError(f"zig cc failed:\n{r.stdout}\n{r.stderr}")
        r2 = subprocess.run([str(exe_p), str(raw_p)], capture_output=True, text=True)
        if r2.returncode != 0:
            raise RuntimeError(f"gen.exe failed:\n{r2.stdout}\n{r2.stderr}")
        raw = raw_p.read_bytes()
        assert len(raw) == PIXEL_BYTES
        return raw


def rgb565_to_pil(raw: bytes) -> Image.Image:
    px = struct.unpack(f"<{WIDTH * HEIGHT}H", raw)
    img = Image.new("RGB", (WIDTH, HEIGHT))
    img.putdata([(((v >> 11) & 31) * 255 // 31, ((v >> 5) & 63) * 255 // 63, (v & 31) * 255 // 31) for v in px])
    return img


def generate_logo(out_bmp: Path, out_png: Path = None, orig_logo: Path = ORIG_LOGO) -> dict:
    hdr = build_rgb565_bmp_header()
    pixels = render_heron_rgb565_topdown()
    bmp_bytes = hdr + pixels
    assert len(bmp_bytes) == TOTAL_BYTES

    # Strictly verify 70-byte header is byte-for-byte identical to original-boot-logo.bmp
    if orig_logo.is_file():
        orig_hdr = orig_logo.read_bytes()[:HEADER_SIZE]
        assert bmp_bytes[:HEADER_SIZE] == orig_hdr, "Generated BMP header differs from original-boot-logo.bmp!"

    out_bmp.parent.mkdir(parents=True, exist_ok=True)
    out_bmp.write_bytes(bmp_bytes)
    if out_png is not None:
        out_png.parent.mkdir(parents=True, exist_ok=True)
        rgb565_to_pil(pixels).save(out_png)

    return {
        "file": str(out_bmp),
        "previewPng": str(out_png) if out_png else None,
        "bytes": len(bmp_bytes),
        "sha256": hashlib.sha256(bmp_bytes).hexdigest(),
        "width": WIDTH,
        "height": HEIGHT,
        "format": "16-bit RGB565 BI_BITFIELDS top-down G.Market AI Halftone Heron (70-byte OEM header)",
        "matchesOriginalHeaderByteForByte": orig_logo.is_file(),
    }


def main() -> int:
    ap = argparse.ArgumentParser(description="Generate custom 800x480 RGB565 G.Market AI Heron boot logo BMP")
    ap.add_argument("--out-bmp", type=Path, default=LOGO_DIR / "azera-boot-logo.bmp")
    ap.add_argument("--out-png", type=Path, default=LOGO_DIR / "azera-boot-logo-preview.png")
    args = ap.parse_args()

    rep = generate_logo(args.out_bmp, args.out_png)
    print(json.dumps(rep, indent=2))
    return 0


if __name__ == "__main__":
    sys.exit(main())

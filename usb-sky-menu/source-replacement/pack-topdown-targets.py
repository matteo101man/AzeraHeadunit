"""Extract and pack top-down detected vehicle & pedestrian sprites matching the
2013 Hyundai Azera HG orthographic OEM style into assets/topdown-targets.h.

Uses border flood-fill alpha extraction (so bright silver metallic highlights inside
the car/jacket stay 100% solid opaque!) with white-fringe de-matting and subtle baked
ambient contact shadows matching pack-azera-topdown.py across all 3 top-down zoom LODs:
  Zoom 0 (31 mm/px): Car 64x144 (+pad -> 72x152), Person 28x28 (+pad -> 34x34)
  Zoom 1 (55 mm/px): Car 36x82  (+pad -> 42x88),  Person 20x20 (+pad -> 24x24)
  Zoom 2 (95 mm/px): Car 22x48  (+pad -> 26x52),  Person 16x16 (+pad -> 20x20)
"""
from collections import deque
from pathlib import Path
import shutil
import numpy as np
from PIL import Image, ImageFilter

HERE = Path(__file__).resolve().parent
ASSETS = HERE / "assets"

CAR_RAW = Path(r"C:\Users\Matteo\.gemini\antigravity\brain\c71fb75a-abc9-4210-a94a-8b85812928c2\topdown_car_target_raw_1796073586350.jpg")
PER_RAW = Path(r"C:\Users\Matteo\.gemini\antigravity\brain\c71fb75a-abc9-4210-a94a-8b85812928c2\topdown_person_target_raw_1796073599744.jpg")
HDR_OUT = ASSETS / "topdown-targets.h"

CAR_LODS = [
    ("close",  144, 4),
    ("medium",  82, 3),
    ("wide",    48, 2),
]
PER_LODS = [
    ("close",   28, 3),
    ("medium",  20, 2),
    ("wide",    16, 2),
]

def rgb565(r: int, g: int, b: int) -> int:
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)

def extract_white_bg_rgba(img: Image.Image) -> Image.Image:
    """Border flood-fill removes exterior white background while preserving interior metallic highlights."""
    rgb = np.asarray(img.convert("RGB"), dtype=np.uint8)
    h, w, _ = rgb.shape
    min_c = rgb.min(axis=2)
    max_c = rgb.max(axis=2)
    sat = max_c.astype(np.int16) - min_c.astype(np.int16)
    is_bg_cand = (min_c >= 232) & (sat <= 16)

    bg = np.zeros((h, w), dtype=bool)
    q = deque()
    for x in range(w):
        if is_bg_cand[0, x]:
            bg[0, x] = True; q.append((0, x))
        if is_bg_cand[h - 1, x]:
            bg[h - 1, x] = True; q.append((h - 1, x))
    for y in range(h):
        if is_bg_cand[y, 0] and not bg[y, 0]:
            bg[y, 0] = True; q.append((y, 0))
        if is_bg_cand[y, w - 1] and not bg[y, w - 1]:
            bg[y, w - 1] = True; q.append((y, w - 1))

    while q:
        cy, cx = q.popleft()
        for ny, nx in ((cy - 1, cx), (cy + 1, cx), (cy, cx - 1), (cy, cx + 1)):
            if 0 <= ny < h and 0 <= nx < w and not bg[ny, nx] and is_bg_cand[ny, nx]:
                bg[ny, nx] = True
                q.append((ny, nx))

    alpha = np.where(bg, 0, 255).astype(np.uint8)
    # Soft 1-px erosion/anti-alias on border pixels touching bg to kill white JPEG fringe
    bg_dil = np.zeros_like(bg)
    bg_dil[1:, :] |= bg[:-1, :]
    bg_dil[:-1, :] |= bg[1:, :]
    bg_dil[:, 1:] |= bg[:, :-1]
    bg_dil[:, :-1] |= bg[:, 1:]
    edge = (~bg) & bg_dil

    out = np.zeros((h, w, 4), dtype=np.uint8)
    out[:, :, :3] = rgb
    out[:, :, 3] = alpha

    # De-fringe 1-px boundary against white: darken high-luma edge pixels softly
    ey, ex = np.where(edge)
    for y, x in zip(ey, ex):
        r, g, b = int(rgb[y, x, 0]), int(rgb[y, x, 1]), int(rgb[y, x, 2])
        lum = (r + g + b) // 3
        if lum > 200:
            a_new = max(0, min(255, int((248 - lum) * 255 / 48)))
            out[y, x, 3] = a_new
            out[y, x, 0] = max(0, r - 60)
            out[y, x, 1] = max(0, g - 60)
            out[y, x, 2] = max(0, b - 60)

    im_out = Image.fromarray(out, "RGBA")
    bbox = im_out.getbbox()
    assert bbox is not None
    return im_out.crop(bbox)

def make_lod(rgba: Image.Image, target_h: int, pad: int, aspect_w_over_h: float | None = None) -> Image.Image:
    w0, h0 = rgba.size
    if aspect_w_over_h is not None:
        target_w = max(8, round(target_h * aspect_w_over_h))
    else:
        target_w = max(8, round(target_h * w0 / h0))
    if target_w & 1: target_w += 1
    if target_h & 1: target_h += 1
    spr = rgba.resize((target_w, target_h), Image.Resampling.LANCZOS)

    fw, fh = target_w + pad * 2, target_h + pad * 2
    alpha = spr.split()[3]
    shad_a = Image.new("L", (fw, fh), 0)
    shad_a.paste(alpha, (pad, pad + max(1, pad // 2)))
    shad_a = shad_a.filter(ImageFilter.GaussianBlur(radius=max(1.1, pad * 0.6)))
    shad_a = shad_a.point(lambda v: int(v * 0.62))

    canvas = Image.new("RGBA", (fw, fh), (0, 0, 0, 0))
    sh = Image.new("RGBA", (fw, fh), (6, 8, 12, 255))
    sh.putalpha(shad_a)
    canvas = Image.alpha_composite(canvas, sh)

    fg = Image.new("RGBA", (fw, fh), (0, 0, 0, 0))
    fg.paste(spr, (pad, pad))
    return Image.alpha_composite(canvas, fg)

def emit_sprite_array(lines, sym_prefix, lods_spec, imgs):
    total_bytes = 0
    entries = []
    for (name, _, pad), im in zip(lods_spec, imgs):
        w, h = im.size
        bw, bh = w - pad * 2, h - pad * 2
        px = list(im.get_flattened_data()) if hasattr(im, "get_flattened_data") else list(im.getdata())
        rgbs = [rgb565(r, g, b) for r, g, b, a in px]
        alphas = [a for r, g, b, a in px]
        r_sym = f"{sym_prefix}_{name}_rgb"
        a_sym = f"{sym_prefix}_{name}_a"
        lines.append(f"static const unsigned short {r_sym}[{w*h}] = {{")
        for i in range(0, len(rgbs), 16):
            lines.append(" " + ",".join(f"0x{v:04x}u" for v in rgbs[i:i+16]) + ",")
        lines.append("};")
        lines.append(f"static const unsigned char {a_sym}[{w*h}] = {{")
        for i in range(0, len(alphas), 24):
            lines.append(" " + ",".join(str(v) for v in alphas[i:i+24]) + ",")
        lines.append("};")
        entries.append((w, h, bw, bh, r_sym, a_sym))
        total_bytes += w * h * 3
    lines.append(f"static const GM_TD_TARGET_SPRITE {sym_prefix}[3] = {{")
    for w, h, bw, bh, rs, as_ in entries:
        lines.append(f" {{ {w}, {h}, {bw}, {bh}, {rs}, {as_} }},")
    lines.append("};")
    return total_bytes

def main():
    ASSETS.mkdir(parents=True, exist_ok=True)
    shutil.copy2(CAR_RAW, ASSETS / "topdown-car-target-raw.jpg")
    shutil.copy2(PER_RAW, ASSETS / "topdown-person-target-raw.jpg")

    car_rgba = extract_white_bg_rgba(Image.open(CAR_RAW))
    per_rgba = extract_white_bg_rgba(Image.open(PER_RAW))
    car_rgba.save(ASSETS / "topdown-car-target.png")
    per_rgba.save(ASSETS / "topdown-person-target.png")

    car_imgs = [make_lod(car_rgba, h, pad, 200 / 460) for _, h, pad in CAR_LODS]
    per_imgs = [make_lod(per_rgba, h, pad, None) for _, h, pad in PER_LODS]

    lines = [
        "/* Auto-generated by pack-topdown-targets.py.",
        " * Top-down detected car (silver sedan) and pedestrian sprites matching the",
        " * Phantom Black 2013 Hyundai Azera HG orthographic OEM style in 3 zoom LODs. */",
        "#ifndef GM_TOPDOWN_TARGETS_H",
        "#define GM_TOPDOWN_TARGETS_H",
        "typedef struct { unsigned short w, h, body_w, body_h; const unsigned short *rgb; const unsigned char *a; } GM_TD_TARGET_SPRITE;",
    ]
    b1 = emit_sprite_array(lines, "gm_td_car_spr", CAR_LODS, car_imgs)
    b2 = emit_sprite_array(lines, "gm_td_person_spr", PER_LODS, per_imgs)
    lines.append("#endif")
    HDR_OUT.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"Wrote {HDR_OUT} (car={b1:,} B, person={b2:,} B, total={b1+b2:,} B)")
    for (n, _, _), im in zip(CAR_LODS, car_imgs):
        print(f"  car    {n:6s}: {im.size}")
    for (n, _, _), im in zip(PER_LODS, per_imgs):
        print(f"  person {n:6s}: {im.size}")

if __name__ == "__main__":
    main()

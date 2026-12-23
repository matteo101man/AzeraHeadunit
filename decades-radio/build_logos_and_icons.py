"""Pack native G Market decade icons (All / 70s / 80s / 90s) into assets/decades/packed.h
and generate crisp retro radio station logos (48x48 premultiplied BGRA .argb for CE AlphaBlend
plus 192x192 PNG previews) for every station in decades-radio/sources.json.

If a real/custom PNG exists at decades-radio/custom_logos/<station_id>.png, it is used
automatically; otherwise a station-specific vintage badge logo is rendered at 4x supersampling.
"""
from collections import deque
from pathlib import Path
import json
from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
ASSETS_DEC = ROOT / "usb-sky-menu" / "source-replacement" / "assets" / "decades"
ARTIFACT_DIR = Path(r"C:\Users\Matteo\.gemini\antigravity\brain\497de8bb-d118-4b77-88eb-bbcda7218fad")
LOGOS_PNG = HERE / "logos"
CUSTOM_LOGOS = HERE / "custom_logos"
STAGED_LOGOS = HERE / "staged" / "Decades" / "logos"

DECADE_SOURCES = {
    "all":  ("all_1795478162561.jpg", False),
    "d70s": ("d70s_1795478172433.jpg", True),
    "d80s": ("d80s_1795478181988.jpg", False),
    "d90s": ("d90s_1795478192051.jpg", True),
}


def flood_key_white(img: Image.Image, center_hole: bool = False) -> Image.Image:
    """Flood-fill remove exterior near-white background (and optional vinyl/CD center hole)
    with soft anti-aliased edge feathering so interior cream highlights stay 100% opaque."""
    im = img.convert("RGBA")
    w, h = im.size
    px = im.load()

    def is_bg(r, g, b):
        return r >= 236 and g >= 236 and b >= 236 and max(r, g, b) - min(r, g, b) <= 18

    visited = bytearray(w * h)
    q = deque()
    for x in range(w):
        for y in (0, h - 1):
            r, g, b, _ = px[x, y]
            if is_bg(r, g, b):
                visited[y * w + x] = 1
                q.append((x, y))
    for y in range(h):
        for x in (0, w - 1):
            if not visited[y * w + x]:
                r, g, b, _ = px[x, y]
                if is_bg(r, g, b):
                    visited[y * w + x] = 1
                    q.append((x, y))
    if center_hole:
        cx, cy = w // 2, h // 2
        r, g, b, _ = px[cx, cy]
        if is_bg(r, g, b) and not visited[cy * w + cx]:
            visited[cy * w + cx] = 1
            q.append((cx, cy))

    while q:
        x, y = q.popleft()
        for nx, ny in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
            if 0 <= nx < w and 0 <= ny < h and not visited[ny * w + nx]:
                r, g, b, _ = px[nx, ny]
                if is_bg(r, g, b):
                    visited[ny * w + nx] = 1
                    q.append((nx, ny))

    # Zero exterior alpha and softly feather 1-2px boundary into anti-aliased contour
    for y in range(h):
        for x in range(w):
            if visited[y * w + x]:
                px[x, y] = (0, 0, 0, 0)
            else:
                # Check if touching removed background; feather pale halo pixels
                r, g, b, a = px[x, y]
                touch = False
                for nx, ny in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
                    if 0 <= nx < w and 0 <= ny < h and visited[ny * w + nx]:
                        touch = True
                        break
                if touch:
                    lum = (r + g + b) // 3
                    if lum > 200:
                        na = max(0, min(255, int((242 - lum) * 6)))
                        px[x, y] = (r, g, b, na)

    # Trim transparent border with small margin & square-center at 512x512
    bbox = im.getbbox()
    if bbox:
        cropped = im.crop(bbox)
        cw, ch = cropped.size
        side = int(max(cw, ch) * 1.12)
        canvas = Image.new("RGBA", (side, side), (0, 0, 0, 0))
        canvas.paste(cropped, ((side - cw) // 2, (side - ch) // 2))
        im = canvas.resize((512, 512), Image.Resampling.LANCZOS)
    return im


def to_premul_bgra_bottom_up(img: Image.Image, size: int) -> bytes:
    resized = img.convert("RGBA").resize((size, size), Image.Resampling.LANCZOS).transpose(Image.Transpose.FLIP_TOP_BOTTOM)
    data = bytearray()
    for r, g, b, a in resized.getdata():
        data.extend(((b * a + 127) // 255, (g * a + 127) // 255, (r * a + 127) // 255, a))
    assert len(data) == size * size * 4
    return bytes(data)


def pack_decade_icons():
    ASSETS_DEC.mkdir(parents=True, exist_ok=True)
    names = ["all", "d70s", "d80s", "d90s"]
    sizes = [32, 64]
    parts = []
    for name in names:
        src_name, hole = DECADE_SOURCES[name]
        png_path = ASSETS_DEC / f"{name}.png"
        art_path = ARTIFACT_DIR / src_name
        if art_path.is_file():
            clean = flood_key_white(Image.open(art_path), center_hole=hole)
            clean.save(png_path)
        else:
            clean = Image.open(png_path).convert("RGBA")
        for sz in sizes:
            raw = to_premul_bgra_bottom_up(clean, sz)
            words = [int.from_bytes(raw[i:i + 4], "little") for i in range(0, len(raw), 4)]
            arr = "\n".join(",".join(f"{w}u" for w in words[i:i + 8]) + "," for i in range(0, len(words), 8))
            parts.append(f"static const unsigned int gm_dec_icon_{name}_{sz}[]={{\n{arr}\n}};")

    for idx, sz in enumerate(sizes):
        pass
    tbl = ",".join(
        "{" + ",".join(f"gm_dec_icon_{n}_{sz}" for n in names) + "}"
        for sz in sizes
    )
    parts.append(f"static const unsigned int*const gm_dec_icon_pixels[2][4]={{{tbl}}};")
    out = ASSETS_DEC / "packed.h"
    out.write_text(
        "/* Generated by decades-radio/build_logos_and_icons.py; premultiplied BGRA for CE AlphaBlend. */\n"
        + "\n".join(parts) + "\n",
        encoding="ascii",
    )
    print(f"Packed native G Market decade icons -> {out} ({out.stat().st_size} bytes)")


# ---- Bespoke vintage station badge specs (4x supersampled 192x192 -> 48x48 .argb) ----
# Each spec: (top_text, bottom_text, bg1, bg2, accent, text_color, motif)
# Motifs: 'sunburst', 'stripes', 'lightning', 'bridge', 'stamp', 'waves', 'sun', 'moon', 'tricolor', 'vinyl', 'cd', 'crown'
LOGO_SPECS = {
    # 70s US
    "us-70s-kfrc":          ("KFRC",   "610 AM",  (228, 92, 46),  (176, 48, 36),  (255, 218, 92),  (255, 250, 232), "sunburst"),
    "us-70s-wplj":          ("WPLJ",   "95.5",    (235, 138, 48), (192, 74, 48),  (255, 236, 170), (255, 252, 240), "stripes"),
    # 70s JP
    "jp-70s-fmtokyo":       ("FM80",   "TOKYO",   (248, 242, 224),(228, 218, 194),(214, 54, 62),   (36, 52, 84),    "sun"),
    "jp-70s-fm-tapes":      ("FM JP",  "1979",    (226, 168, 78), (186, 118, 48), (252, 244, 216), (48, 34, 24),    "vinyl"),
    # 70s IT
    "it-70s-rmi":           ("RMI",    "101.0",   (248, 245, 232),(234, 228, 210),(214, 64, 58),   (34, 68, 52),    "tricolor"),
    "it-70s-rmc":           ("RMC",    "105.5",   (36, 62, 114),  (22, 40, 82),   (246, 198, 72),  (255, 248, 222), "crown"),
    # 80s US
    "us-80s-z100":          ("Z100",   "100.3",   (222, 46, 54),  (168, 24, 38),  (255, 224, 64),  (255, 252, 236), "lightning"),
    "us-80s-kfog":          ("KFOG",   "104.5",   (58, 134, 186), (34, 88, 138),  (234, 108, 62),  (255, 252, 242), "bridge"),
    "us-80s-kyuu":          ("KYUU",   "99.7",    (234, 96, 134), (176, 56, 108), (255, 232, 112), (255, 252, 245), "stripes"),
    "us-80s-kmel":          ("KMEL",   "106.1",   (242, 168, 44), (204, 114, 28), (44, 68, 124),   (255, 252, 240), "sunburst"),
    "us-80s-kroq":          ("KROQ",   "106.7",   (42, 46, 58),   (26, 28, 38),   (250, 214, 62),  (255, 250, 220), "stamp"),
    # 80s JP
    "jp-80s-jwave":         ("J-WAVE", "81.3",    (44, 152, 212), (28, 96, 162),  (148, 234, 230), (255, 253, 245), "waves"),
    "jp-80s-tokyo-yokohama":("FM84.7", "80.0",    (68, 174, 216), (42, 122, 176), (255, 226, 118), (255, 253, 245), "waves"),
    "jp-80s-fm-tapes":      ("FM JP",  "80s",     (82, 154, 206), (52, 108, 164), (255, 164, 134), (255, 253, 245), "stripes"),
    "jp-80s-nhk-sound":     ("NHK",    "FM",      (56, 102, 168), (36, 70, 128),  (152, 224, 186), (255, 253, 245), "waves"),
    # 80s IT
    "it-80s-stereonotte":   ("RAI",    "91.7",    (40, 86, 154),  (24, 54, 112),  (255, 222, 118), (255, 252, 240), "moon"),
    "it-80s-lady-radio":    ("LADY",   "90.8",    (224, 92, 116), (176, 54, 84),  (255, 234, 176), (255, 252, 244), "sunburst"),
    "it-80s-base101":       ("BASE",   "101",     (46, 136, 118), (28, 94, 86),   (255, 220, 96),  (255, 252, 242), "tricolor"),
    "it-80s-studio-b4":     ("OMBRA",  "80s",     (108, 76, 156), (72, 46, 118),  (255, 188, 110), (255, 252, 244), "moon"),
    # 90s US
    "us-90s-kroq":          ("KROQ",   "106.7",   (44, 48, 62),   (24, 28, 40),   (244, 86, 68),   (255, 234, 88),  "stamp"),
    "us-90s-z100":          ("Z100",   "KIIS",    (142, 74, 192), (88, 44, 146),  (110, 236, 224), (255, 252, 246), "cd"),
    # 90s JP
    "jp-90s-tokyofm":       ("TFM",    "80.0",    (42, 108, 194), (26, 72, 148),  (255, 242, 128), (255, 253, 246), "cd"),
    "jp-90s-jwave-late":    ("J-WAVE", "NIGHT",   (36, 56, 116),  (22, 34, 78),   (112, 232, 224), (255, 253, 246), "moon"),
    # 90s IT
    "it-90s-deejay":        ("DEEJAY", "107.0",   (244, 198, 46), (218, 154, 26), (212, 46, 46),   (32, 34, 42),    "vinyl"),
    "it-90s-rin":           ("IT FM",  "98.4",    (42, 146, 108), (26, 102, 78),  (255, 224, 96),  (255, 253, 244), "tricolor"),
    # 70s-90s Brazil
    "br-70s-mundial":       ("MUNDL",  "860 AM",  (28, 138, 72),  (18, 92, 50),   (248, 212, 48),  (255, 252, 236), "brazil"),
    "br-70s-excelsior":     ("EXCEL",  "90.5",    (234, 142, 34), (188, 86, 26),  (252, 224, 72),  (255, 252, 240), "vinyl"),
    "br-80s-excelsior":     ("PIRATA", "90.5",    (32, 128, 84),  (20, 84, 62),   (252, 216, 56),  (255, 252, 238), "brazil"),
    "br-80s-cidade":        ("CIDADE", "102.9",   (218, 56, 68),  (164, 34, 52),  (252, 222, 68),  (255, 252, 240), "stripes"),
    "br-90s-jovempan":      ("J.PAN",  "100.9",   (222, 42, 46),  (162, 22, 32),  (255, 224, 68),  (255, 252, 242), "lightning"),
    "br-90s-transamerica":  ("TRANS",  "100.1",   (36, 118, 174), (22, 76, 126),  (250, 216, 58),  (255, 252, 244), "brazil"),
    # Multi-genre US (Disco, Soul/R&B, Freestyle/Dance, Hip-Hop, Smooth Jazz)
    "us-70s-wktu":          ("92KTU",  "DISCO",   (174, 52, 168), (112, 28, 126), (255, 214, 72),  (255, 252, 244), "sunburst"),
    "us-80s-wbls":          ("WBLS",   "107.5",   (124, 48, 138), (74, 24, 96),   (248, 198, 72),  (255, 250, 234), "crown"),
    "us-80s-hot103":        ("HOT103", "103.5",   (232, 72, 44),  (182, 32, 46),  (255, 226, 64),  (255, 252, 240), "lightning"),
    "us-90s-wkcr":          ("WKCR",   "HIPHOP",  (44, 52, 68),   (24, 28, 42),   (242, 168, 44),  (255, 248, 224), "stamp"),
    "us-90s-kksf":          ("KKSF",   "JAZZ",    (38, 114, 152), (24, 68, 108),  (246, 194, 92),  (255, 252, 242), "moon"),
}


def load_font(size: int, bold: bool = True):
    candidates = [
        r"C:\Windows\Fonts\arialbd.ttf" if bold else r"C:\Windows\Fonts\arial.ttf",
        r"C:\Windows\Fonts\segoeuib.ttf" if bold else r"C:\Windows\Fonts\segoeui.ttf",
        r"C:\Windows\Fonts\calibrib.ttf",
    ]
    for c in candidates:
        if Path(c).is_file():
            return ImageFont.truetype(c, size)
    return ImageFont.load_default()


def render_station_logo(sid: str, st: dict) -> Image.Image:
    """Render a crisp 192x192 (4x supersampled) retro station badge matching G Market's
    rounded cel-shaded contour aesthetic."""
    spec = LOGO_SPECS.get(sid)
    if not spec:
        name = (st.get("name") or sid).split()[0][:6].upper()
        dec = (st.get("decade") or "FM").upper()
        spec = (name, dec, (72, 134, 196), (44, 90, 148), (255, 224, 112), (255, 252, 244), "waves")
    top, bot, bg1, bg2, accent, fg, motif = spec

    S = 192
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)

    # Outer contour (matches G Market's soft navy outline #3f6899)
    pad = 8
    rad = 42
    d.rounded_rectangle([pad, pad, S - pad, S - pad], radius=rad, fill=(52, 86, 128, 255))

    # Inner two-tone vertical fill
    inner = pad + 8
    irad = rad - 6
    body = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    bd_solid = ImageDraw.Draw(body)
    for y in range(inner, S - inner):
        t = (y - inner) / max(1, (S - 2 * inner - 1))
        c = tuple(int(bg1[k] * (1 - t) + bg2[k] * t) for k in range(3)) + (255,)
        bd_solid.line([(inner, y), (S - inner, y)], fill=c)

    # Draw motifs and highlights onto an alpha-composited overlay so translucency blends smoothly
    ov = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    bd = ImageDraw.Draw(ov)
    if motif == "tricolor":
        bd.rectangle([inner, inner, inner + 54, inner + 22], fill=(46, 152, 82, 245))
        bd.rectangle([inner + 54, inner, S - inner - 54, inner + 22], fill=(252, 250, 242, 245))
        bd.rectangle([S - inner - 54, inner, S - inner, inner + 22], fill=(214, 58, 54, 245))
    elif motif == "brazil":
        bd.polygon([(S // 2, 20), (S - 20, S // 2), (S // 2, S - 20), (20, S // 2)], fill=(248, 214, 48, 125))
        bd.ellipse([S // 2 - 36, S // 2 - 36, S // 2 + 36, S // 2 + 36], fill=(24, 62, 146, 145))
    elif motif == "sun":
        bd.ellipse([S // 2 - 42, 28, S // 2 + 42, 112], fill=accent + (235,))
    elif motif == "sunburst":
        for k in range(0, 360, 30):
            bd.pieslice([-20, -20, S + 20, S + 20], k, k + 14, fill=accent + (68,))
    elif motif == "stripes":
        bd.rectangle([inner, 24, S - inner, 38], fill=accent + (185,))
        bd.rectangle([inner, 44, S - inner, 52], fill=accent + (120,))
    elif motif == "lightning":
        bolt = [(118, 18), (82, 88), (110, 88), (76, 168), (138, 76), (108, 76)]
        bd.polygon(bolt, fill=accent + (155,))
    elif motif == "bridge":
        bd.arc([16, 108, S - 16, 204], 195, 345, fill=accent + (225,), width=10)
        bd.line([(56, 98), (56, 168)], fill=accent + (225,), width=8)
        bd.line([(136, 98), (136, 168)], fill=accent + (225,), width=8)
    elif motif == "waves":
        for rr in (56, 82, 108):
            bd.arc([S // 2 - rr, 14, S // 2 + rr, 14 + rr * 2], 210, 330, fill=accent + (175,), width=7)
    elif motif == "moon":
        bd.ellipse([118, 22, 162, 66], fill=accent + (235,))
        bd.ellipse([132, 18, 172, 58], fill=bg1 + (255,))
    elif motif == "vinyl":
        bd.ellipse([26, 26, S - 26, S - 26], outline=accent + (165,), width=6)
        bd.ellipse([44, 44, S - 44, S - 44], outline=accent + (115,), width=4)
    elif motif == "cd":
        bd.pieslice([16, 16, S - 16, S - 16], 210, 260, fill=accent + (110,))
        bd.pieslice([16, 16, S - 16, S - 16], 30, 80, fill=(255, 220, 245, 95))
    elif motif == "crown":
        bd.polygon([(64, 52), (72, 26), (88, 42), (96, 22), (104, 42), (120, 26), (128, 52)], fill=accent + (240,))
    elif motif == "stamp":
        bd.rounded_rectangle([inner + 8, inner + 8, S - inner - 8, S - inner - 8], radius=24, outline=accent + (230,), width=7)
    body = Image.alpha_composite(body, ov)

    # Gentle top cel highlight + dark bottom frequency pill (alpha-composited)
    ov2 = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d2 = ImageDraw.Draw(ov2)
    d2.rounded_rectangle([inner + 14, inner + 6, S - inner - 14, inner + 28], radius=12, fill=(255, 255, 255, 52))
    d2.rounded_rectangle([inner + 14, 118, S - inner - 14, 164], radius=16, fill=(18, 30, 52, 200))
    body = Image.alpha_composite(body, ov2)

    # Clip body to rounded rect mask
    mask = Image.new("L", (S, S), 0)
    ImageDraw.Draw(mask).rounded_rectangle([inner, inner, S - inner, S - inner], radius=irad, fill=255)
    im.paste(body, (0, 0), mask)

    # Crisp centered typography
    d = ImageDraw.Draw(im, "RGBA")
    f_size = 46 if len(top) <= 4 else (38 if len(top) == 5 else 33)
    f_top = load_font(f_size, bold=True)
    f_bot = load_font(28 if len(bot) <= 5 else 24, bold=True)

    tb = d.textbbox((0, 0), top, font=f_top)
    tw, th = tb[2] - tb[0], tb[3] - tb[1]
    tx, ty = (S - tw) // 2 - tb[0], 72 - th // 2 - tb[1]
    shadow_col = (18, 28, 48, 215) if sum(fg) > 400 else (255, 255, 255, 200)
    for ox, oy in ((-2, 2), (2, 2), (0, 3)):
        d.text((tx + ox, ty + oy), top, font=f_top, fill=shadow_col)
    d.text((tx, ty), top, font=f_top, fill=fg + (255,))

    bb = d.textbbox((0, 0), bot, font=f_bot)
    bw, bh = bb[2] - bb[0], bb[3] - bb[1]
    bx, by = (S - bw) // 2 - bb[0], 141 - bh // 2 - bb[1]
    d.text((bx, by), bot, font=f_bot, fill=(255, 250, 224, 255))

    return im


def build_station_logos():
    cfg = json.loads((HERE / "sources.json").read_text(encoding="utf-8"))
    LOGOS_PNG.mkdir(parents=True, exist_ok=True)
    CUSTOM_LOGOS.mkdir(parents=True, exist_ok=True)
    STAGED_LOGOS.mkdir(parents=True, exist_ok=True)

    # Convert custom generated Timeless Citypop artwork (flood-key white -> clean rounded badge PNG)
    citypop_art = ARTIFACT_DIR / "timeless_citypop_badge_v2_1795489360859.jpg"
    citypop_png = CUSTOM_LOGOS / "gl-80s-citypop.png"
    if citypop_art.is_file() and not citypop_png.is_file():
        clean = flood_key_white(Image.open(citypop_art), center_hole=False)
        clean.save(citypop_png)

    stations = cfg["stations"]
    thumbs = []
    for st in stations:
        sid = st["id"]
        custom = CUSTOM_LOGOS / f"{sid}.png"
        if custom.is_file():
            im = Image.open(custom).convert("RGBA")
        else:
            im = render_station_logo(sid, st)
        im.save(LOGOS_PNG / f"{sid}.png")
        raw = to_premul_bgra_bottom_up(im, 48)
        (STAGED_LOGOS / f"{sid}.argb").write_bytes(raw)
        thumbs.append((sid, im.resize((96, 96), Image.Resampling.LANCZOS)))

    # Save contact sheet preview for visual inspection
    cols = 6
    rows = (len(thumbs) + cols - 1) // cols
    sheet = Image.new("RGBA", (cols * 116 + 20, rows * 124 + 20), (242, 249, 255, 255))
    sd = ImageDraw.Draw(sheet)
    f = load_font(12, bold=True)
    for i, (sid, th) in enumerate(thumbs):
        r, c = divmod(i, cols)
        x, y = 20 + c * 116, 16 + r * 124
        sheet.paste(th, (x, y), th)
        sd.text((x, y + 100), sid[:16], font=f, fill=(29, 61, 99, 255))
    sheet.save(LOGOS_PNG / "_contact_sheet.png")
    print(f"Built {len(stations)} station logos (48x48 .argb -> {STAGED_LOGOS}, sheet -> {LOGOS_PNG / '_contact_sheet.png'})")


if __name__ == "__main__":
    pack_decade_icons()
    build_station_logos()

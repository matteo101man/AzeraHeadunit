"""Generate 4x supersampled (192x192 -> 48x48) bespoke Augusta, GA FM station
icons + offline station metadata table packed into:
  usb-sky-menu/source-replacement/assets/fm-stations/packed.h

Each 48x48 icon is converted to bottom-up premultiplied BGRA (matching WinCE
CreateDIBSection + AlphaBlend 0x01ff0000u), quantized to <=128 RGBA colors via
FASTOCTREE, and RLE-compressed (byte < 128 = literal index; byte >= 128 = run
of (byte - 126) copies of next index byte). Typical total size: ~45-55 KB for
all 30 Augusta stations + 1 generic FM fallback badge.
"""
from __future__ import annotations

import math
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
OUT_H = HERE / "assets" / "fm-stations" / "packed.h"

# Genre IDs (0 = All filter only; 1..8 = concrete genres)
GENRES = [
    ("All", "All Stations", "#335C85"),
    ("Country", "Country", "#B91C1C"),
    ("Hip-Hop", "Hip-Hop & R&B", "#DC2626"),
    ("Pop", "Pop / Top 40", "#DB2777"),
    ("Rock", "Classic Rock", "#334155"),
    ("Hits/AC", "Hits / AC", "#0284C7"),
    ("Jazz/R&B", "Jazz / Urban AC", "#6D28D9"),
    ("News", "News / Talk", "#1D4ED8"),
    ("Gospel", "Gospel / Christian", "#0D9488"),
]

GENRE_BY_FULL = {full: idx for idx, (_, full, _) in enumerate(GENRES)}

# 30 verified active Augusta, GA / CSRA FM stations sorted by frequency (10 kHz units)
# Tuple fields:
#   (freq_10khz, callsign, title, genre_full, subformat, slogan, city,
#    c_primary, c_secondary, c_text, monogram, motif)
STATIONS = [
    (8830,  "WAFJ",    "The JOY FM",         "Gospel / Christian", "Contemporary Christian",
     "Positive, Encouraging Music",   "Belvedere, SC",  "#F97316", "#0D9488", "#FFFFFF", "JOY",   "sunburst"),
    (8870,  "WBIJ",    "88.7 The Song",      "Gospel / Christian", "Contemporary Christian",
     "The Family Radio Network",      "Saluda, SC",     "#1D4ED8", "#F59E0B", "#FFFFFF", "SONG",  "note"),
    (8910,  "WLJK",    "SC Public Radio",    "News / Talk",        "Public Radio / NPR & Classical",
     "Voice of South Carolina",       "Aiken, SC",      "#0F294A", "#0891B2", "#FFFFFF", "SCPR",  "waves"),
    (8950,  "WQAI",    "Air1 89.5",          "Gospel / Christian", "Christian Worship",
     "Worship Now",                   "Thomson, GA",    "#1E40AF", "#06B6D4", "#FFFFFF", "AIR1",  "wings"),
    (9070,  "WACG-FM", "GPB Radio",          "News / Talk",        "Public Radio / NPR News & Talk",
     "Georgia Public Broadcasting",   "Augusta, GA",    "#003366", "#D97706", "#FFFFFF", "GPB",   "tower"),
    (9110,  "WKER-FM", "Saint Paul Radio",   "Gospel / Christian", "Catholic Religious (EWTN)",
     "Catholic Radio for the CSRA",   "McCormick, SC",  "#991B1B", "#D97706", "#FEF3C7", "ST.P",  "cross"),
    (9170,  "WLPE",    "GNN Radio 91.7",     "Gospel / Christian", "Christian Talk & Teaching",
     "Good News Network",             "Augusta, GA",    "#1E3A8A", "#38BDF8", "#FFFFFF", "GNN",   "beacon"),
    (9230,  "WAEG",    "Smooth Jazz 92.3",   "Jazz / Urban AC",    "Smooth Jazz",
     "Augusta's Smooth Jazz",         "Evans, GA",      "#0F172A", "#D97706", "#FBBF24", "JAZZ",  "sax"),
    (9270,  "WLFW",    "The Life FM",        "Gospel / Christian", "Southern Gospel",
     "Good News, Great Music",        "Johnston, SC",   "#065F46", "#F59E0B", "#FFFFFF", "LIFE",  "sunrise"),
    (9290,  "WYBO",    "92.9 The SoulMine",  "Jazz / Urban AC",    "Classic Soul / Beach Music",
     "Classic Soul & Beach Music",    "Waynesboro, GA", "#581C87", "#F59E0B", "#111827", "SOUL",  "vinyl"),
    (9390,  "WDRR",    "93.9 Bob FM",        "Hits / AC",          "Classic Hits / Adult Hits",
     "The '80s and More",             "Martinez, GA",   "#DC2626", "#111827", "#FFFFFF", "BOB",   "stripes"),
    (9430,  "WTHP",    "GNN Radio 94.3",     "Gospel / Christian", "Christian Talk & Music",
     "Good News Network",             "Gibson, GA",     "#1E3A8A", "#38BDF8", "#FFFFFF", "GNN",   "waves"),
    (9470,  "WAAW",    "Shout 94.7",         "Gospel / Christian", "Urban Gospel",
     "Inspiration & Gospel for CSRA", "Williston, SC",  "#7E22CE", "#FACC15", "#FFFFFF", "SHOUT", "starburst"),
    (9510,  "WGAC-FM", "NewsTalk WGAC",      "News / Talk",        "News / Talk / Braves & UGA",
     "Augusta's News, Talk & Info",   "Harlem, GA",     "#1D4ED8", "#B91C1C", "#FFFFFF", "WGAC",  "mic"),
    (9630,  "WKSP",    "96.3 KISS-FM",       "Jazz / Urban AC",    "Urban Adult Contemporary",
     "Augusta's R&B & Old School",    "Aiken, SC",      "#E11D48", "#111827", "#FFFFFF", "KISS",  "heart"),
    (9690,  "WTHB-FM", "Praise 96.9",        "Gospel / Christian", "Urban Gospel",
     "Your Praise & Inspiration",     "Wrens, GA",      "#1E40AF", "#EAB308", "#FFFFFF", "PRAISE", "dove"),
    (9730,  "WMFJ-LP", "97 Oasis Radio",     "Gospel / Christian", "Spanish & Christian LPFM",
     "Community Radio",               "Augusta, GA",    "#0D9488", "#F97316", "#FFFFFF", "OASIS", "oasis"),
    (9770,  "W249EF",  "Hot 97.7",           "Hip-Hop & R&B",      "Classic Hip-Hop & Throwback",
     "Augusta's Throwback Hip-Hop",   "Augusta, GA",    "#EF4444", "#09090B", "#FFFFFF", "HOT",   "flame"),
    (9790,  "WIIZ",    "The Wiz 97.9",       "Hip-Hop & R&B",      "Mainstream Urban / Hip-Hop",
     "CSRA Hip-Hop & R&B",            "Blackville, SC", "#FACC15", "#DC2626", "#111827", "WIZ",   "crown"),
    (9830,  "WHHD",    "Party 98.3",         "Pop / Top 40",       "Top 40 / CHR",
     "Augusta's #1 Hit Music",        "Clearwater, SC", "#EC4899", "#7C3AED", "#06B6D4", "PARTY", "eq"),
    (9950,  "WKXC-FM", "Kicks 99",           "Country",            "Country",
     "Today's Best Country",          "Aiken, SC",      "#B91C1C", "#1E3A8A", "#FFFFFF", "KICKS", "star"),
    (10030, "WRMK-LP", "Faith Filled Radio", "Gospel / Christian", "Christian Community LPFM",
     "Faith-Filled Radio",            "Augusta, GA",    "#2563EB", "#F59E0B", "#FFFFFF", "FAITH", "cross"),
    (10090, "WAKB",    "Magic 100.9",        "Jazz / Urban AC",    "Urban Adult Contemporary",
     "CSRA's Heritage Urban AC",      "Hephzibah, GA",  "#1D4ED8", "#FACC15", "#FFFFFF", "MAGIC", "sparkles"),
    (10230, "WEKL",    "K-LOVE 102.3",       "Gospel / Christian", "Contemporary Christian",
     "Positive, Encouraging K-LOVE",  "Augusta, GA",    "#0284C7", "#1D4ED8", "#FFFFFF", "KLOVE", "heart"),
    (10310, "WFXA-FM", "Foxie 103 Jamz",     "Hip-Hop & R&B",      "Mainstream Urban / Hip-Hop",
     "Augusta's Hip-Hop & R&B",       "Augusta, GA",    "#DC2626", "#FACC15", "#111827", "FOXIE", "fox"),
    (10430, "WBBQ-FM", "104.3 WBBQ",         "Hits / AC",          "Adult Contemporary",
     "Augusta's Most Music",          "Augusta, GA",    "#0284C7", "#DC2626", "#FFFFFF", "WBBQ",  "dial"),
    (10570, "WLUB",    "105.7 The Bull",     "Country",            "Country",
     "Augusta's New Country Leader",  "Augusta, GA",    "#DC2626", "#18181B", "#FFFFFF", "BULL",  "bull"),
    (10630, "W292EE",  "Eagle 106.3",        "Classic Rock",       "Classic Rock",
     "Augusta's Classic Rock",        "Augusta, GA",    "#18181B", "#B91C1C", "#E4E4E7", "EAGLE", "eagle"),
    (10710, "WYFA",    "BBN Radio 107.1",    "Gospel / Christian", "Christian / Sacred Music",
     "Bible Broadcasting Network",    "Waynesboro, GA", "#881337", "#D97706", "#FFFFFF", "BBN",   "shield"),
    (10770, "WPRW-FM", "Power 107",          "Hip-Hop & R&B",      "Hip-Hop & R&B",
     "Augusta's #1 Blazin' Hip-Hop",  "Martinez, GA",   "#09090B", "#06B6D4", "#F43F5E", "POWER", "bolt"),
]


def hex_rgb(s: str) -> tuple[int, int, int]:
    s = s.lstrip("#")
    return (int(s[0:2], 16), int(s[2:4], 16), int(s[4:6], 16))


def rgb_lum(c: tuple[int, int, int]) -> float:
    return 0.299 * c[0] + 0.587 * c[1] + 0.114 * c[2]


def mix(a: tuple[int, int, int], b: tuple[int, int, int], t: float) -> tuple[int, int, int]:
    return tuple(max(0, min(255, int(a[k] * (1.0 - t) + b[k] * t))) for k in range(3))


def load_font(size: int, bold: bool = True):
    candidates = [
        r"C:\Windows\Fonts\arialbd.ttf" if bold else r"C:\Windows\Fonts\arial.ttf",
        r"C:\Windows\Fonts\segoeuib.ttf" if bold else r"C:\Windows\Fonts\segoeui.ttf",
        r"C:\Windows\Fonts\impact.ttf",
        r"C:\Windows\Fonts\calibrib.ttf",
    ]
    for path in candidates:
        if Path(path).is_file():
            return ImageFont.truetype(path, size)
    return ImageFont.load_default()


def star_points(cx: float, cy: float, r_out: float, r_in: float, n: int = 5, rot_deg: float = -90.0):
    pts = []
    for i in range(n * 2):
        ang = math.radians(rot_deg + i * 180.0 / n)
        r = r_out if i % 2 == 0 else r_in
        pts.append((cx + r * math.cos(ang), cy + r * math.sin(ang)))
    return pts


def draw_motif(bd: ImageDraw.ImageDraw, motif: str, S: int, inner: int,
               c1: tuple[int, int, int], c2: tuple[int, int, int], c3: tuple[int, int, int]):
    cx = S // 2
    hi = c2 if rgb_lum(c2) > 90 else mix(c2, (255, 255, 255), 0.35)
    soft = hi + (135,)
    bright = hi + (215,)

    if motif == "sunburst":
        for k in range(0, 360, 30):
            bd.pieslice([-24, -24, S + 24, S + 24], k, k + 14, fill=(255, 240, 160, 72))
        bd.ellipse([cx - 32, 22, cx + 32, 86], fill=c2 + (140,))
    elif motif == "note":
        # Stylized musical eighth note + soft acoustic waves
        bd.ellipse([54, 72, 88, 98], fill=bright)
        bd.ellipse([104, 62, 138, 88], fill=bright)
        bd.rectangle([80, 26, 90, 84], fill=bright)
        bd.rectangle([130, 18, 140, 74], fill=bright)
        bd.polygon([(80, 24), (140, 14), (140, 28), (80, 38)], fill=bright)
    elif motif == "waves":
        for rr in (42, 66, 90):
            bd.arc([cx - rr, 16, cx + rr, 16 + rr * 2], 210, 330, fill=bright, width=8)
        bd.ellipse([cx - 8, 52, cx + 8, 68], fill=bright)
    elif motif == "wings":
        # Soaring sound wings
        bd.polygon([(cx, 54), (34, 24), (48, 56), (38, 72), (cx, 74)], fill=soft)
        bd.polygon([(cx, 54), (S - 34, 24), (S - 48, 56), (S - 38, 72), (cx, 74)], fill=soft)
        for rr in (34, 56):
            bd.arc([cx - rr, 20, cx + rr, 20 + rr * 2], 205, 335, fill=bright, width=6)
    elif motif == "tower":
        # Broadcast tower + signal arcs
        bd.polygon([(cx, 24), (cx - 28, 118), (cx - 16, 118), (cx, 48), (cx + 16, 118), (cx + 28, 118)], fill=soft)
        bd.ellipse([cx - 9, 20, cx + 9, 38], fill=bright)
        for rr in (26, 46):
            bd.arc([cx - rr, 29 - rr, cx + rr, 29 + rr], 145, 215, fill=bright, width=6)
            bd.arc([cx - rr, 29 - rr, cx + rr, 29 + rr], 325, 395, fill=bright, width=6)
    elif motif == "cross":
        # Radiant cross with soft golden halo
        bd.ellipse([cx - 44, 18, cx + 44, 106], fill=c2 + (70,))
        bd.rounded_rectangle([cx - 9, 20, cx + 9, 106], radius=4, fill=bright)
        bd.rounded_rectangle([cx - 34, 42, cx + 34, 58], radius=4, fill=bright)
    elif motif == "beacon":
        # Radiant beacon beams from top center
        for ang in (-55, -28, 0, 28, 55):
            rad = math.radians(90 + ang)
            rad2 = math.radians(90 + ang + 12)
            bd.polygon([(cx, 22),
                        (cx + 135 * math.cos(rad), 22 + 135 * math.sin(rad)),
                        (cx + 135 * math.cos(rad2), 22 + 135 * math.sin(rad2))], fill=c2 + (68,))
        bd.ellipse([cx - 14, 16, cx + 14, 44], fill=bright)
    elif motif == "sax":
        # Crescent moon + smooth night jazz notes
        bd.ellipse([116, 20, 162, 66], fill=c3 + (225,))
        bd.ellipse([130, 16, 174, 58], fill=c1 + (255,))
        # Smooth sweeping wave curve
        bd.arc([24, 30, 148, 128], 160, 320, fill=c2 + (170,), width=9)
        bd.ellipse([40, 26, 54, 40], fill=c3 + (180,))
        bd.ellipse([66, 20, 76, 30], fill=c3 + (150,))
    elif motif == "sunrise":
        for k in range(180, 360, 24):
            bd.pieslice([20, 24, S - 20, S + 24], k, k + 12, fill=c2 + (88,))
        bd.ellipse([cx - 38, 42, cx + 38, 118], fill=c2 + (165,))
    elif motif == "vinyl":
        # Classic grooved vinyl record with gold label
        bd.ellipse([26, 20, S - 26, S - 32], fill=(22, 16, 32, 160), outline=c2 + (220,), width=6)
        bd.ellipse([44, 38, S - 44, S - 50], outline=c2 + (140,), width=4)
        bd.ellipse([66, 60, S - 66, S - 72], fill=c2 + (180,))
    elif motif == "stripes":
        # Retro diagonal bold band
        bd.polygon([(inner, 20), (inner + 54, 20), (inner, 74)], fill=(255, 255, 255, 75))
        bd.rectangle([inner, 24, S - inner, 38], fill=(18, 22, 30, 180))
        bd.rectangle([inner, 44, S - inner, 52], fill=(255, 255, 255, 130))
    elif motif == "starburst":
        pts = star_points(cx, 66, 66, 40, n=10, rot_deg=-90)
        bd.polygon(pts, fill=c2 + (115,))
        pts2 = star_points(cx, 66, 46, 26, n=10, rot_deg=-72)
        bd.polygon(pts2, fill=c2 + (95,))
    elif motif == "mic":
        # Broadcast studio microphone
        bd.rounded_rectangle([cx - 22, 20, cx + 22, 74], radius=20, fill=(255, 255, 255, 85), outline=(255, 255, 255, 200), width=5)
        for gy in (34, 46, 58):
            bd.line([(cx - 16, gy), (cx + 16, gy)], fill=c2 + (200,), width=4)
        bd.arc([cx - 34, 34, cx + 34, 92], 0, 180, fill=(255, 255, 255, 195), width=6)
        bd.line([(cx, 92), (cx, 114)], fill=(255, 255, 255, 195), width=6)
    elif motif == "heart":
        # Bold glossy heart
        hcol = (mix(c1, (255, 224, 238), 0.52) if rgb_lum(c2) < 60 else hi) + (215,)
        bd.ellipse([cx - 46, 24, cx + 4, 74], fill=hcol)
        bd.ellipse([cx - 4, 24, cx + 46, 74], fill=hcol)
        bd.polygon([(cx - 44, 54), (cx + 44, 54), (cx, 108)], fill=hcol)
    elif motif == "dove":
        # Stylized golden dove wings + rays
        for k in range(200, 345, 24):
            bd.pieslice([10, 10, S - 10, S - 10], k, k + 10, fill=c2 + (78,))
        bd.polygon([(cx, 66), (38, 30), (62, 70), (cx, 82), (S - 62, 70), (S - 38, 30)], fill=c2 + (205,))
    elif motif == "oasis":
        # Warm sun + layered turquoise waves
        bd.ellipse([cx - 34, 20, cx + 34, 88], fill=c2 + (190,))
        for wy in (86, 102):
            bd.arc([24, wy - 14, 108, wy + 18], 180, 360, fill=(255, 255, 255, 145), width=6)
            bd.arc([84, wy - 14, 168, wy + 18], 0, 180, fill=(255, 255, 255, 145), width=6)
    elif motif == "flame":
        # Classic hip-hop flame silhouette
        bd.polygon([(cx, 16), (cx + 34, 54), (cx + 42, 96), (cx, 114), (cx - 42, 96), (cx - 34, 54)], fill=(255, 190, 48, 170))
        bd.polygon([(cx, 34), (cx + 20, 68), (cx, 104), (cx - 20, 68)], fill=(255, 240, 140, 185))
    elif motif == "crown":
        # Bold golden/crimson 3-peak crown
        bd.polygon([(46, 62), (56, 24), (78, 46), (cx, 18), (114, 46), (136, 24), (146, 62)], fill=c2 + (235,))
        bd.rectangle([48, 60, 144, 72], fill=c2 + (235,))
    elif motif == "eq":
        # Pop party neon equalizer bars
        bars = [42, 74, 54, 88, 64, 46]
        bx = 30
        for bh in bars:
            bd.rounded_rectangle([bx, 114 - bh, bx + 18, 114], radius=5, fill=c3 + (175,))
            bx += 22
        # Corner sparkle
        pts = star_points(150, 36, 16, 5, n=4, rot_deg=0)
        bd.polygon(pts, fill=(255, 255, 255, 220))
    elif motif == "star":
        # Big country 5-point Lone Star + stripe
        bd.rectangle([inner, 22, S - inner, 34], fill=c2 + (190,))
        pts = star_points(cx, 66, 56, 24, n=5, rot_deg=-90)
        bd.polygon(pts, fill=(255, 232, 140, 155), outline=(255, 255, 255, 175))
    elif motif == "sparkles":
        # Magic 4-point stars
        bd.polygon(star_points(54, 42, 24, 7, n=4, rot_deg=0), fill=c2 + (225,))
        bd.polygon(star_points(142, 38, 18, 5, n=4, rot_deg=0), fill=c2 + (210,))
        bd.polygon(star_points(cx, 72, 42, 13, n=4, rot_deg=0), fill=c2 + (125,))
    elif motif == "fox":
        # Stylized fox ears + diamond crest
        bd.polygon([(40, 74), (54, 22), (88, 56)], fill=c2 + (215,))
        bd.polygon([(152, 74), (138, 22), (104, 56)], fill=c2 + (215,))
        bd.polygon([(cx, 38), (138, 74), (cx, 112), (54, 74)], fill=c2 + (125,))
    elif motif == "dial":
        # Classic FM dial ticks + needle
        bd.arc([24, 24, S - 24, S - 10], 195, 345, fill=(255, 255, 255, 180), width=7)
        for deg in range(210, 340, 20):
            r = math.radians(deg)
            bd.line([(cx + 56 * math.cos(r), 104 + 56 * math.sin(r)),
                     (cx + 72 * math.cos(r), 104 + 72 * math.sin(r))], fill=(255, 255, 255, 195), width=5)
        bd.line([(cx, 102), (cx + 28, 36)], fill=c2 + (235,), width=8)
    elif motif == "bull":
        # Bold curved bull horns silhouette
        bd.arc([28, 16, 164, 92], 10, 170, fill=(255, 242, 220, 210), width=16)
        bd.polygon([(cx - 28, 66), (cx + 28, 66), (cx + 18, 108), (cx - 18, 108)], fill=(30, 30, 34, 150))
    elif motif == "eagle":
        # Classic rock spread eagle wings + crimson lightning accent
        bd.polygon([(cx, 54), (24, 24), (42, 62), (28, 80), (cx - 14, 78)], fill=c2 + (210,))
        bd.polygon([(cx, 54), (S - 24, 24), (S - 42, 62), (S - 28, 80), (cx + 14, 78)], fill=c2 + (210,))
        bd.polygon([(cx, 26), (cx + 18, 64), (cx, 94), (cx - 18, 64)], fill=(235, 235, 242, 130))
    elif motif == "shield":
        # Classic heritage crest shield
        bd.polygon([(46, 24), (146, 24), (142, 74), (cx, 114), (50, 74)],
                   fill=c2 + (95,), outline=c2 + (225,))
        bd.line([(cx, 28), (cx, 106)], fill=c2 + (170,), width=5)
        bd.line([(54, 56), (138, 56)], fill=c2 + (170,), width=5)
    elif motif == "bolt":
        # High-voltage neon lightning bolt
        bolt = [(116, 16), (72, 74), (104, 74), (74, 126), (134, 62), (102, 62)]
        bd.polygon(bolt, fill=c2 + (215,))
        bd.polygon([(122, 22), (84, 70), (106, 70), (88, 110)], fill=c3 + (155,))
    elif motif == "radio_generic":
        for rr in (34, 58, 82):
            bd.arc([cx - rr, 18, cx + rr, 18 + rr * 2], 210, 330, fill=(255, 242, 175, 215), width=8)
        bd.ellipse([cx - 10, 56, cx + 10, 76], fill=(255, 242, 175, 235))


def render_badge(top: str, bot: str, c_pri: str, c_sec: str, c_txt: str, motif: str) -> Image.Image:
    c1 = hex_rgb(c_pri)
    c2 = hex_rgb(c_sec)
    c3 = hex_rgb(c_txt)

    # Create rich two-tone vertical gradient from primary toward a deep blend with secondary
    bg_top = c1
    bg_bot = mix(c1, c2, 0.55)
    if abs(rgb_lum(bg_top) - rgb_lum(bg_bot)) < 18 and bg_top == bg_bot:
        bg_bot = mix(c1, (10, 14, 24), 0.35)

    S = 192
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)

    # Outer contour (matches G Market's warm ink/navy outline)
    pad = 8
    rad = 42
    border_col = mix(c1, (28, 34, 46), 0.65)
    d.rounded_rectangle([pad, pad, S - pad, S - pad], radius=rad, fill=border_col + (255,))

    # Inner rounded gradient body
    inner = pad + 8
    irad = rad - 6
    body = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    bd_solid = ImageDraw.Draw(body)
    for y in range(inner, S - inner):
        t = (y - inner) / max(1, (S - 2 * inner - 1))
        col = mix(bg_top, bg_bot, t) + (255,)
        bd_solid.line([(inner, y), (S - inner, y)], fill=col)

    # Draw motif overlay
    ov = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    draw_motif(ImageDraw.Draw(ov), motif, S, inner, c1, c2, c3)
    body = Image.alpha_composite(body, ov)

    # Top gloss + high-contrast bottom frequency pill
    ov2 = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d2 = ImageDraw.Draw(ov2)
    d2.rounded_rectangle([inner + 14, inner + 6, S - inner - 14, inner + 28], radius=12, fill=(255, 255, 255, 52))
    # Pill color: dark translucent navy/ink for crisp light frequency text
    pill_fill = (14, 22, 38, 218)
    pill_outline = mix(c2, (255, 255, 255), 0.35) + (165,)
    d2.rounded_rectangle([inner + 12, 118, S - inner - 12, 166], radius=18, fill=pill_fill, outline=pill_outline, width=3)
    body = Image.alpha_composite(body, ov2)

    # Clip body to rounded rect mask
    mask = Image.new("L", (S, S), 0)
    ImageDraw.Draw(mask).rounded_rectangle([inner, inner, S - inner, S - inner], radius=irad, fill=255)
    im.paste(body, (0, 0), mask)

    # Typography: ensure crisp contrast against background
    d = ImageDraw.Draw(im, "RGBA")
    bg_mid_lum = rgb_lum(mix(bg_top, bg_bot, 0.4))
    fg = c3
    if abs(rgb_lum(fg) - bg_mid_lum) < 65:
        fg = (255, 255, 255) if bg_mid_lum < 145 else (18, 22, 34)
    shadow = (12, 18, 32, 230) if rgb_lum(fg) > 125 else (255, 255, 255, 215)

    n = len(top)
    f_size = 50 if n <= 3 else (42 if n == 4 else (35 if n == 5 else 30))
    f_top = load_font(f_size, bold=True)
    f_bot = load_font(30 if len(bot) <= 5 else 26, bold=True)

    tb = d.textbbox((0, 0), top, font=f_top)
    tw, th = tb[2] - tb[0], tb[3] - tb[1]
    tx, ty = (S - tw) // 2 - tb[0], 70 - th // 2 - tb[1]
    for ox, oy in ((-3, 2), (3, 2), (0, 4), (-2, -2), (2, -2)):
        d.text((tx + ox, ty + oy), top, font=f_top, fill=shadow)
    d.text((tx, ty), top, font=f_top, fill=fg + (255,))

    bb = d.textbbox((0, 0), bot, font=f_bot)
    bw, bh = bb[2] - bb[0], bb[3] - bb[1]
    bx, by = (S - bw) // 2 - bb[0], 142 - bh // 2 - bb[1]
    d.text((bx, by), bot, font=f_bot, fill=(255, 252, 228, 255))

    return im


def pack_icon_rle(im_hi: Image.Image, size: int = 48) -> tuple[list[int], bytes]:
    """Downsample 4x -> 48x48, flip bottom-up for WinCE DIB, quantize to <=128
    RGBA colors, convert palette to premultiplied BGRA U32, and RLE-encode."""
    small = (
        im_hi.convert("RGBA")
        .resize((size, size), Image.Resampling.LANCZOS)
        .transpose(Image.Transpose.FLIP_TOP_BOTTOM)
    )
    q = small.quantize(colors=128, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE)
    assert q.palette and q.palette.mode == "RGBA", f"Unexpected palette mode: {q.palette.mode if q.palette else None}"
    raw_pal = q.palette.tobytes()
    px = list(q.get_flattened_data())
    assert len(px) == size * size
    max_idx = max(px) if px else 0
    assert max_idx < 128

    pal_u32: list[int] = []
    for i in range(max_idx + 1):
        r, g, b, a = raw_pal[i * 4 : i * 4 + 4]
        bp = (b * a + 127) // 255
        gp = (g * a + 127) // 255
        rp = (r * a + 127) // 255
        pal_u32.append(bp | (gp << 8) | (rp << 16) | (a << 24))

    # Simple 7-bit RLE:
    #   b < 128  -> literal pixel pal[b]
    #   b >= 128 -> run of (b - 126) copies (2..129) of next byte idx
    out = bytearray()
    i = 0
    n = len(px)
    while i < n:
        v = px[i]
        run = 1
        while i + run < n and px[i + run] == v and run < 129:
            run += 1
        if run >= 2:
            out.append(126 + run)
            out.append(v)
            i += run
        else:
            out.append(v)
            i += 1
    # Verify RLE round-trip matches exact pixel count and values
    decoded = []
    k = 0
    while k < len(out):
        b = out[k]
        k += 1
        if b >= 128:
            cnt = b - 126
            val = out[k]
            k += 1
            decoded.extend([val] * cnt)
        else:
            decoded.append(b)
    assert decoded == px, "RLE round-trip mismatch"
    return pal_u32, bytes(out)


def rgb_cref(hex_str: str) -> str:
    r, g, b = hex_rgb(hex_str)
    val = r | (g << 8) | (b << 16)
    return f"0x{val:06x}u"


def c_esc(s: str) -> str:
    return s.replace("\\", "\\\\").replace('"', '\\"')


def freq_str(freq_10khz: int) -> str:
    return f"{freq_10khz // 100}.{(freq_10khz % 100) // 10}"


def generate(preview_path: Path | None = None):
    pal_pool: list[int] = []
    rle_pool = bytearray()
    pal_offs: list[int] = []
    rle_offs: list[int] = []
    rle_lens: list[int] = []

    thumbs: list[tuple[str, Image.Image]] = []

    # 30 Augusta stations
    for st in STATIONS:
        freq, call, title, genre_full, subfmt, slogan, city, c1, c2, c3, mono, motif = st
        fstr = freq_str(freq)
        hi = render_badge(mono, fstr, c1, c2, c3, motif)
        pal, rle = pack_icon_rle(hi, 48)
        pal_offs.append(len(pal_pool))
        pal_pool.extend(pal)
        rle_offs.append(len(rle_pool))
        rle_lens.append(len(rle))
        rle_pool.extend(rle)
        thumbs.append((f"{fstr} {title[:12]}", hi.resize((64, 64), Image.Resampling.LANCZOS)))

    # Index 30: Generic FM fallback badge
    gen_hi = render_badge("FM", "RADIO", "#2563EB", "#06B6D4", "#FFFFFF", "radio_generic")
    gpal, grle = pack_icon_rle(gen_hi, 48)
    pal_offs.append(len(pal_pool))
    pal_pool.extend(gpal)
    rle_offs.append(len(rle_pool))
    rle_lens.append(len(grle))
    rle_pool.extend(grle)
    thumbs.append(("FM Generic", gen_hi.resize((64, 64), Image.Resampling.LANCZOS)))

    # Emit compact packed.h
    lines: list[str] = [
        "/* Generated by draw-fm-station-icons.py; offline Augusta, GA FM directory + 48x48 RLE-packed icons. */",
        f"#define GM_FM_STATION_COUNT {len(STATIONS)}",
        f"#define GM_FM_ICON_COUNT {len(STATIONS) + 1}",
        f"#define GM_FM_ICON_GENERIC {len(STATIONS)}",
        "#define GM_FM_ICON_SZ 48",
        f"#define GM_FM_GENRE_COUNT {len(GENRES)}",
        "",
        "typedef struct {",
        " const W *short_name;",
        " const W *full_name;",
        " U32 color;",
        "} GM_FM_GENRE;",
        "",
        "typedef struct {",
        " U32 freq_10khz;",
        " unsigned char genre_id;",
        " unsigned char icon_id;",
        " U32 color_pri, color_sec, color_txt;",
        " const W *callsign;",
        " const W *title;",
        " const W *subformat;",
        " const W *slogan;",
        " const W *city;",
        "} GM_FM_STATION;",
        "",
        "static const GM_FM_GENRE gm_fm_genres[GM_FM_GENRE_COUNT] = {",
    ]
    for short_name, full_name, col in GENRES:
        lines.append(f' {{L("{c_esc(short_name)}"), L("{c_esc(full_name)}"), {rgb_cref(col)}}},')
    lines.append("};")
    lines.append("")
    lines.append("static const GM_FM_STATION gm_fm_stations[GM_FM_STATION_COUNT] = {")
    for idx, st in enumerate(STATIONS):
        freq, call, title, genre_full, subfmt, slogan, city, c1, c2, c3, _, _ = st
        gid = GENRE_BY_FULL[genre_full]
        lines.append(
            f' {{{freq}u, {gid}u, {idx}u, {rgb_cref(c1)}, {rgb_cref(c2)}, {rgb_cref(c3)}, '
            f'L("{c_esc(call)}"), L("{c_esc(title)}"), L("{c_esc(subfmt)}"), '
            f'L("{c_esc(slogan)}"), L("{c_esc(city)}")}},'
        )
    lines.append("};")
    lines.append("")

    # Palette & RLE index offsets
    lines.append("static const unsigned short gm_fm_pal_off[GM_FM_ICON_COUNT] = {")
    lines.append(" " + ",".join(str(x) for x in pal_offs))
    lines.append("};")
    lines.append("static const unsigned int gm_fm_rle_off[GM_FM_ICON_COUNT] = {")
    lines.append(" " + ",".join(str(x) for x in rle_offs))
    lines.append("};")
    lines.append("static const unsigned short gm_fm_rle_len[GM_FM_ICON_COUNT] = {")
    lines.append(" " + ",".join(str(x) for x in rle_lens))
    lines.append("};")
    lines.append("")

    # Palette pool (premultiplied BGRA U32)
    lines.append(f"static const U32 gm_fm_pal_pool[{len(pal_pool)}] = {{")
    for i in range(0, len(pal_pool), 8):
        chunk = ",".join(f"0x{w:08x}u" for w in pal_pool[i : i + 8])
        lines.append(f" {chunk},")
    lines.append("};")
    lines.append("")

    # RLE index bytes
    lines.append(f"static const unsigned char gm_fm_rle_pool[{len(rle_pool)}] = {{")
    for i in range(0, len(rle_pool), 20):
        chunk = ",".join(str(b) for b in rle_pool[i : i + 20])
        lines.append(f" {chunk},")
    lines.append("};")
    lines.append("")

    OUT_H.parent.mkdir(parents=True, exist_ok=True)
    OUT_H.write_text("\n".join(lines), encoding="ascii")

    pal_bytes = len(pal_pool) * 4
    rle_bytes = len(rle_pool)
    print(
        f"Generated {OUT_H}\n"
        f"  Icons: {len(STATIONS)} stations + 1 generic = {len(STATIONS) + 1}\n"
        f"  Palette pool: {len(pal_pool)} entries ({pal_bytes} bytes)\n"
        f"  RLE pixel pool: {rle_bytes} bytes\n"
        f"  Total icon payload in .rodata: {pal_bytes + rle_bytes} bytes ({(pal_bytes + rle_bytes)/1024:.1f} KB)"
    )

    if preview_path is not None:
        cols = 6
        rows = (len(thumbs) + cols - 1) // cols
        sheet = Image.new("RGBA", (cols * 116 + 20, rows * 92 + 20), (242, 249, 255, 255))
        sd = ImageDraw.Draw(sheet)
        f = load_font(11, bold=True)
        for i, (lbl, th) in enumerate(thumbs):
            r, c = divmod(i, cols)
            x, y = 24 + c * 116, 14 + r * 92
            sheet.paste(th, (x + 18, y), th)
            sd.text((x, y + 68), lbl, font=f, fill=(29, 61, 99, 255))
        preview_path.parent.mkdir(parents=True, exist_ok=True)
        sheet.save(preview_path)
        print(f"  Contact sheet saved -> {preview_path}")


if __name__ == "__main__":
    import sys

    preview = Path(sys.argv[1]) if len(sys.argv) > 1 else None
    generate(preview)

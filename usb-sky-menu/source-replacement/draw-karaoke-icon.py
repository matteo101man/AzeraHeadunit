"""Draw the Karaoke tile artwork in the same flat aero-v2 style as the other
G Market icons (cream + soft blue fills, thick dark-blue outline, green note
accents) and write assets/aero-v2/karaoke.png (1024x1024 RGBA, transparent).
Run pack-aero-icons.py afterwards to regenerate packed.h."""
from pathlib import Path
from PIL import Image, ImageDraw
HERE = Path(__file__).resolve().parent
S = 1024; OUT = HERE / 'assets/aero-v2/karaoke.png'
INK = (59, 96, 150, 255); BLUE = (126, 178, 232, 255); BLUE_HI = (176, 210, 245, 255); BLUE_LO = (92, 140, 206, 255)
CREAM = (246, 232, 214, 255); DOT = (110, 128, 150, 255); GREEN = (141, 207, 150, 255); GREEN_HI = (186, 232, 190, 255)
W = 30  # outline width at 1024 px (matches ~4 px at 128)

im = Image.new('RGBA', (S, S), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
def poly(points, fill): d.polygon(points, fill=fill); d.line(points + [points[0]], fill=INK, width=W, joint='curve')
def ellipse(box, fill): d.ellipse(box, fill=fill, outline=INK, width=W)

# Handle: a tapered bar tilted ~35 degrees, from the grip end (lower left) to the head.
import math
ang = math.radians(-35); cx, cy = 400, 620
def rot(x, y): return (cx + x * math.cos(ang) - y * math.sin(ang), cy + x * math.sin(ang) + y * math.cos(ang))
handle = [rot(-60, 40), rot(-48, 380), rot(48, 380), rot(60, 40)]
poly(handle, BLUE)
d.line([rot(-30, 80), rot(-24, 340)], fill=BLUE_HI, width=22)                  # gloss stripe
band = [rot(-66, 20), rot(-64, 90), rot(64, 90), rot(66, 20)]; poly(band, BLUE_LO)  # collar ring
sw = [rot(-22, 200), rot(-22, 270), rot(22, 270), rot(22, 200)]; poly(sw, GREEN)   # on/off switch

# Ball head with a mesh grille (cream with dots), gloss highlight.
hx, hy = rot(0, -80); R = 235
ellipse([hx - R, hy - R, hx + R, hy + R], CREAM)
for gy in range(-180, 181, 60):
    for gx in range(-180, 181, 60):
        if gx * gx + gy * gy < 185 * 185: d.ellipse([hx + gx - 16, hy + gy - 16, hx + gx + 16, hy + gy + 16], fill=DOT)
d.arc([hx - R + 40, hy - R + 40, hx + R - 40, hy + R - 40], 200, 250, fill=(255, 255, 255, 230), width=26)

# Music notes floating up to the right, like the radio icon's note accent.
def note(x, y, s, beamed):
    global W
    keep, W = W, 22
    if beamed:
        ellipse([x, y, x + 92 * s, y + 70 * s], GREEN); ellipse([x + 150 * s, y - 40 * s, x + 242 * s, y + 30 * s], GREEN)
        d.line([(x + 84 * s, y + 30 * s), (x + 84 * s, y - 170 * s)], fill=INK, width=W)
        d.line([(x + 234 * s, y - 10 * s), (x + 234 * s, y - 210 * s)], fill=INK, width=W)
        poly([(x + 84 * s, y - 170 * s), (x + 234 * s, y - 210 * s), (x + 234 * s, y - 160 * s), (x + 84 * s, y - 120 * s)], GREEN_HI)
        W = keep; return
    if True:
        ellipse([x, y, x + 92 * s, y + 70 * s], GREEN)
        d.line([(x + 84 * s, y + 30 * s), (x + 84 * s, y - 170 * s)], fill=INK, width=W)
        poly([(x + 84 * s, y - 170 * s), (x + 170 * s, y - 120 * s), (x + 150 * s, y - 80 * s), (x + 84 * s, y - 120 * s)], GREEN_HI)
    W = keep
note(650, 420, 1.35, True)
note(780, 800, 1.15, False)
# Small sparkles.
for sx, sy, r in ((640, 170, 34), (910, 330, 26)):
    d.polygon([(sx, sy - r), (sx + r * .3, sy - r * .3), (sx + r, sy), (sx + r * .3, sy + r * .3), (sx, sy + r), (sx - r * .3, sy + r * .3), (sx - r, sy), (sx - r * .3, sy - r * .3)], fill=(255, 241, 170, 255), outline=INK)

im.save(OUT); print('wrote', OUT)

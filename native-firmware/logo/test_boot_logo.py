#!/usr/bin/env python3
"""Automated validation tests for the custom 800x480 Azera RGB565 boot logo."""
from pathlib import Path
import hashlib
import shutil
import struct
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
ORIG_LOGO = ROOT / "analysis" / "firmware" / "original-boot-logo.bmp"
LOGO_DIR = Path(__file__).resolve().parent
OUT_LOGO = LOGO_DIR / "azera-boot-logo.bmp"

from make_boot_logo import (
    HEADER_SIZE,
    HEIGHT,
    PIXEL_BYTES,
    TOTAL_BYTES,
    WIDTH,
    build_rgb565_bmp_header,
    generate_logo,
)


class TestBootLogoGenerator(unittest.TestCase):
    def test_01_header_matches_original_byte_for_byte(self):
        orig = ORIG_LOGO.read_bytes()
        self.assertEqual(len(orig), TOTAL_BYTES)
        self.assertEqual(build_rgb565_bmp_header(), orig[:HEADER_SIZE])

    def test_02_generated_logo_format_size_and_content(self):
        tmp = Path(tempfile.mkdtemp(prefix="azera_logo_test_"))
        try:
            bmp_a = tmp / "logo_a.bmp"
            bmp_b = tmp / "logo_b.bmp"
            rep_a = generate_logo(bmp_a, None)
            rep_b = generate_logo(bmp_b, None)

            # Bit-for-bit determinism
            self.assertEqual(rep_a["sha256"], rep_b["sha256"])

            data = bmp_a.read_bytes()
            orig = ORIG_LOGO.read_bytes()
            self.assertEqual(len(data), 768070)
            self.assertEqual(data[:70], orig[:70])

            # Parse header fields explicitly
            bfType, bfSize, r1, r2, bfOff = struct.unpack_from("<2sIHHI", data, 0)
            self.assertEqual((bfType, bfSize, r1, r2, bfOff), (b"BM", 768070, 0, 0, 70))
            biSize, w, h, planes, bpp, comp, img_sz = struct.unpack_from("<IiiHHII", data, 14)
            self.assertEqual((biSize, w, h, planes, bpp, comp, img_sz), (56, WIDTH, HEIGHT, 1, 16, 3, PIXEL_BYTES))
            rmask, gmask, bmask, amask = struct.unpack_from("<4I", data, 54)
            self.assertEqual((rmask, gmask, bmask, amask), (0xF800, 0x07E0, 0x001F, 0x0000))

            # Ensure image is non-blank, has meaningful halftone shading variation, and fits inside LOGO partition (< 0x11FE00)
            pixels = struct.unpack_from(f"<{WIDTH * HEIGHT}H", data, 70)
            unique_colors = set(pixels)
            self.assertGreaterEqual(len(unique_colors), 4)
            self.assertLessEqual(len(data), 0x11FE00)
        finally:
            shutil.rmtree(tmp, ignore_errors=True)

    def test_03_committed_logo_artifact_valid(self):
        self.assertTrue(OUT_LOGO.is_file(), f"Run make_boot_logo.py first to create {OUT_LOGO}")
        data = OUT_LOGO.read_bytes()
        self.assertEqual(len(data), 768070)
        self.assertEqual(data[:70], ORIG_LOGO.read_bytes()[:70])


if __name__ == "__main__":
    unittest.main(verbosity=2)

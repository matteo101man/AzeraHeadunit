"""Stage the H.264 decode benchmark for the real car (no personal content).

  python stage_car_benchmark.py [target folder, default build/car-benchmark]

Creates <target>/AzeraDecodeBench/ with decode_test.exe, a synthetic 1170x2532
H.264 High clip (same size/profile/bitrate as the iPhone screen stream, from
D:/AzeraEmulators/ffmpeg-src/testdata/bench-1170x2532.h264) named capture.h264,
and README.txt. Copy that folder to the USB stick, open it on the head unit
(Settings > Info > Open CE desktop > My Device > the USB drive), run
decode_test.exe and wait ~1 minute: decode-test.txt then holds the per-frame
decode time on the car's own CPU (the emulator figure is 155 ms/frame, or
112 ms/frame with deblocking skipped).
"""
from pathlib import Path
import shutil, sys
HERE = Path(__file__).resolve().parent
target = Path(sys.argv[1]) if len(sys.argv) > 1 else HERE / 'build' / 'car-benchmark'
out = target / 'AzeraDecodeBench'; out.mkdir(parents=True, exist_ok=True)
shutil.copyfile(HERE / 'build' / 'decode_test_vfp.exe', out / 'decode_test.exe')   # VFP build: NEON crashes on the car
shutil.copyfile('D:/AzeraEmulators/ffmpeg-src/testdata/bench-1170x2532.h264', out / 'capture.h264')
(out / 'README.txt').write_text(
    'Azera H.264 decode benchmark (synthetic test pattern, no personal content)\r\n'
    'Run decode_test.exe from this folder on the head unit, wait about a minute,\r\n'
    'then bring back decode-test.txt (and frame0.pgm, a grayscale picture of the first frame).\r\n'
    'Emulator reference: 155 ms/frame full decode, 112 ms/frame without deblocking.\r\n'
    'Smooth 30 fps mirroring needs about 33 ms/frame.\r\n', encoding='ascii')
print('staged', out)

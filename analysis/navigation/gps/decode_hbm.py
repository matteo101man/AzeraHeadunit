"""Decode DrFish -> HMA2Navi HBM datagrams (UDP 127.0.0.1:29000, 512 bytes).

usage: python -I decode_hbm.py <hbm.bin from gps-probe.c> [--csv out.csv]
       python -I decode_hbm.py --selftest

Offsets below are datagram offsets (payload offset + 8). Evidence for each field
is in gps-findings.md. 'inferred' fields still need confirmation from car data.
"""
import struct, sys, csv

MAS = 3600000.0  # milliarcseconds per degree (DrFish FUN_00011950)

# name, datagram offset, struct fmt, note
FIELDS = [
    ('data_type',     0x00, '<I', '1001 = DrFish->Navi position (2001 = Navi->DrFish reply)'),
    ('seq',           0x04, '<I', '+1 per datagram (5 Hz)'),
    ('status34',      0x3C, '<B', '3 no fix, 4 2D/degraded, 1 good 3D'),
    ('dr_word38',     0x40, '<i', 'DR output word 0x6b (meaning unknown)'),
    ('gps_lon_mas',   0x44, '<i', 'GPS longitude, 1/3,600,000 deg (inferred lon)'),
    ('gps_lat_mas',   0x48, '<i', 'GPS latitude, 1/3,600,000 deg (inferred lat)'),
    ('gps_heading',   0x50, '<d', 'deg, 90-math_angle wrapped 0..360 (inferred: clockwise from north)'),
    ('gps_speed',     0x58, '<d', 'm/s (diag shows x3.6 km/h)'),
    ('gps_alt_m',     0x60, '<i', 'altitude int m (inferred MSL)'),
    ('year',          0x70, '<I', ''),
    ('month',         0x74, '<I', 'inferred'),
    ('day',           0x78, '<I', 'inferred'),
    ('pm',            0x7C, '<I', '1 if hour>=12'),
    ('hour12',        0x80, '<I', ''),
    ('hour',          0x84, '<I', '0..23 (inferred UTC)'),
    ('minute',        0x88, '<I', ''),
    ('second',        0x8C, '<I', ''),
    ('pdop',          0x90, '<d', '99.0 if invalid'),
    ('hdop',          0x98, '<d', '99.0 if invalid'),
    ('sats_used',     0xA0, '<I', 'satellites used in fix'),
    ('fix_type',      0xA4, '<I', '0 none, 1 2D (or weak 3D), 2 3D'),
    ('dr_lon_mas',    0xA8, '<i', 'GPS/DR fused longitude (inferred lon)'),
    ('dr_lat_mas',    0xAC, '<i', 'GPS/DR fused latitude (inferred lat)'),
    ('dr_heading',    0xB0, '<d', 'deg 0..360'),
    ('h_acc',         0xB8, '<H', 'sqrt(varN+varE), inferred metres'),
    ('v_acc',         0xBA, '<H', 'sqrt(varU)'),
    ('dr_speed',      0xC0, '<d', 'm/s'),
    ('tacho_count',   0xC8, '<I', 'speed pulses this epoch'),
    ('d_heading',     0xD0, '<d', 'deg change this epoch'),
    ('dpp',           0xF0, '<d', 'metres per pulse calibration'),
    ('d_time_ms',     0xF8, '<I', 'epoch length ms'),
    ('d_distance',    0x100,'<d', 'm this epoch'),
    ('gyro_sum',      0x108,'<i', 'raw gyro ADC sum this epoch'),
    ('gps_valid',     0x110,'<I', '1 = 2D/3D fix with >2 sats used'),
    ('antenna_ok',    0x114,'<I', ''),
    ('gyro_ok',       0x118,'<I', ''),
    ('tacho_ok',      0x11C,'<I', ''),
    ('reverse',       0x120,'<I', '1 = reverse gear'),
]
SAT_BASE, SAT_STRIDE, SAT_N = 0x124, 11, 12   # +1 PRN, +3 tracked, +4/5 used, +6 C/N0


def decode(dg):
    out = {n: struct.unpack_from(f, dg, o)[0] for n, o, f, _ in FIELDS}
    for k in ('gps', 'dr'):
        out[k + '_lat'] = out[k + '_lat_mas'] / MAS
        out[k + '_lon'] = out[k + '_lon_mas'] / MAS
    out['sats'] = [(dg[b + 1], dg[b + 3], dg[b + 5], dg[b + 6])
                   for b in (SAT_BASE + i * SAT_STRIDE for i in range(SAT_N)) if dg[b + 1]]
    return out


def records(path):
    data = open(path, 'rb').read()
    i = 0
    while i < len(data):
        if data[i:i + 1] == b'#':
            j = data.index(b'\n', i)
            print(data[i:j].decode('ascii', 'replace').rstrip())
            i = j + 1
            continue
        magic, tick, flags = struct.unpack_from('<III', data, i)
        if magic != 0x524D4248:
            raise SystemExit(f'bad record at {i:#x}')
        yield tick, flags, data[i + 12:i + 12 + 512]
        i += 12 + 512


def selftest():
    dg = bytearray(512)
    struct.pack_into('<II', dg, 0, 1001, 7)
    struct.pack_into('<ii', dg, 0x44, int(-83.6 * MAS), int(42.27 * MAS))
    struct.pack_into('<d', dg, 0x58, 13.9)
    struct.pack_into('<I', dg, 0xA4, 2)
    d = decode(bytes(dg))
    assert d['seq'] == 7 and abs(d['gps_lon'] + 83.6) < 1e-6 and abs(d['gps_lat'] - 42.27) < 1e-6
    assert d['gps_speed'] == 13.9 and d['fix_type'] == 2
    print('selftest ok')


if __name__ == '__main__':
    if sys.argv[1:] == ['--selftest']:
        selftest(); raise SystemExit
    rows = []
    for tick, flags, dg in records(sys.argv[1]):
        d = decode(dg)
        d.update(tick=tick, flags=flags)
        rows.append(d)
        print(f"{tick:10d} seq={d['seq']:6d} fix={d['fix_type']} sats={d['sats_used']:2d} "
              f"gps={d['gps_lat']:.6f},{d['gps_lon']:.6f} dr={d['dr_lat']:.6f},{d['dr_lon']:.6f} "
              f"v={d['gps_speed']*3.6:.1f}km/h hdg={d['gps_heading']:.1f} "
              f"{d['year']}-{d['month']:02d}-{d['day']:02d} {d['hour']:02d}:{d['minute']:02d}:{d['second']:02d}")
    if '--csv' in sys.argv and rows:
        keys = [k for k in rows[0] if k != 'sats']
        with open(sys.argv[sys.argv.index('--csv') + 1], 'w', newline='') as f:
            w = csv.DictWriter(f, keys, extrasaction='ignore'); w.writeheader(); w.writerows(rows)

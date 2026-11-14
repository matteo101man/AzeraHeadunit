"""Audit original guest MICOM output without inventing controller replies.

An emitted request proves serialization/dispatch only. This script never treats
the emulator's ACK or its cached source state as physical audio-route proof.
"""
from pathlib import Path
import argparse
import hashlib
import json
import re

ROOT = Path(__file__).resolve().parents[3]
WIRE = re.compile(r'\[t\+([0-9.]+)s\].*Azera guest Micom outbound frame=(\d+) bytes=([0-9A-F ]+)')


def parse(text):
    frames = []
    for line_number, line in enumerate(text.splitlines(), 1):
        match = WIRE.search(line)
        if not match:
            continue
        packet = bytes.fromhex(match[3])
        assert len(packet) >= 6 and packet[0] == 0x16, (line_number, packet.hex())
        assert len(packet) == packet[3] + 5, (line_number, packet.hex())
        checksum = 0
        for byte in packet[1:]:
            checksum ^= byte
        assert checksum == 0, (line_number, packet.hex())
        frames.append({'line': line_number, 'timeSeconds': float(match[1]),
                       'frame': int(match[2]), 'wire': packet.hex(),
                       'device': packet[2], 'function': packet[4],
                       'payload': packet[5:-1].hex()})
    return frames


def audit(path, after=0, expected=None):
    text = path.read_text(errors='replace')
    frames = parse(text)
    selected = [frame for frame in frames if frame['timeSeconds'] >= after]
    requested = []
    if expected is not None:
        request = bytes.fromhex(expected)
        # Conventional request: device, length, function, payload. Strip wire
        # sequence/framing/checksum only after validating the whole wire frame.
        assert len(request) >= 3 and request[1] == len(request) - 2
        requested = [frame for frame in selected
                     if bytes.fromhex(frame['wire'])[2:-1] == request]
    return {
        'log': str(path.resolve()),
        'logSha256': hashlib.sha256(path.read_bytes()).hexdigest(),
        'checksumValidFrames': len(frames), 'afterSeconds': after,
        'simulatedMicomPeer': 'Azera experimental simulated Micom peer enabled' in text,
        'bluetoothSendErrors': text.count('ERROR--SendMessage(m_hBluetooth, WM_COPYDATA'),
        'matchingOriginalRequests': requested,
        'requestObserved': bool(requested) if expected else None,
        'physicalAudioRoutingVerified': False,
        'frames': selected,
        'verificationLimit': 'Original guest outbound packets only; no real MICOM, Parrot module, phone, amplifier, or audible car output.'
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('log', type=Path)
    parser.add_argument('--after', type=float, default=0)
    parser.add_argument('--request', help='Exact device/length/function/payload hex to look for')
    parser.add_argument('--out', type=Path)
    args = parser.parse_args()
    report = audit(args.log, args.after, args.request)
    if args.out:
        args.out.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({key: value for key, value in report.items() if key != 'frames'}, indent=2))


if __name__ == '__main__':
    main()

"""Decode captured, already de-framed Service 01 replies. Never opens a port.

Input JSON: [{"ecu":"7E8", "payload":"41 00 BE 1F A8 13"}, ...]
Keep each ECU separate. Strip adapter headers/ISO-TP framing before input.
"""
import argparse
import json
import re
from pathlib import Path


def decode(records):
    if not isinstance(records, list) or len(records) > 256:
        raise ValueError("Input must be a JSON array of at most 256 captured replies")
    ecus = {}
    for record in records:
        if not isinstance(record, dict):
            raise ValueError("Each reply must be an object")
        ecu, payload = record.get("ecu"), record.get("payload")
        if not isinstance(ecu, str) or not ecu or len(ecu) > 64:
            raise ValueError("Each reply needs a bounded ECU identity")
        if not isinstance(payload, str) or len(payload) > 128:
            raise ValueError("Each reply needs a bounded hex payload")
        compact = re.sub(r"\s+", "", payload)
        if not compact or len(compact) % 2 or not re.fullmatch(r"[0-9a-fA-F]+", compact):
            raise ValueError("Payload must be complete hexadecimal bytes")
        raw = bytes.fromhex(compact)
        if raw[0] != 0x41 or len(raw) < 2 or raw[1] not in (0x00, 0x20, 0x2F):
            raise ValueError("Expected only de-framed positive replies for 0100, 0120 or 012F")
        pid = raw[1]
        if len(raw) != (3 if pid == 0x2F else 6):
            raise ValueError("Wrong diagnostic payload length; remove headers/framing first")
        state = ecus.setdefault(ecu, {})
        value = raw[2:]
        if pid in state and state[pid] != value:
            raise ValueError("Conflicting repeated response; decode one snapshot at a time")
        state[pid] = value
    result = []
    for ecu, replies in ecus.items():
        block20 = bool(replies[0x00][3] & 1) if 0x00 in replies else None
        fuel = bool(replies[0x20][1] & 2) if block20 and 0x20 in replies else None
        item = {"ecu": ecu, "pid20_advertised": block20, "fuel_pid_advertised": fuel,
                "fuel_percent": None, "next_read": "0100", "status": "support_unknown"}
        if block20 is False:
            item.update(next_read=None, status="next_block_not_advertised")
        elif block20:
            item["next_read"] = "0120"
            if fuel is False:
                item.update(next_read=None, status="fuel_not_advertised")
            elif fuel:
                item.update(next_read="012F", status="fuel_advertised_value_missing")
                if 0x2F in replies:
                    item.update(next_read=None, status="valid_captured_fuel",
                                fuel_percent=100 * replies[0x2F][0] / 255)
        if 0x2F in replies and fuel is not True:
            item["unverified_fuel_reply_ignored"] = True
        result.append(item)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture", type=Path, help="JSON capture; no live connection is opened")
    args = parser.parse_args()
    try:
        if args.capture.stat().st_size > 65536:
            raise ValueError("Capture exceeds 64 KiB limit")
        print(json.dumps(decode(json.loads(args.capture.read_text(encoding="utf-8"))), indent=2))
    except (ValueError, OSError) as error:
        parser.exit(2, f"Invalid capture: {error}\n")


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Pure-Python RFC 8032 Ed25519 signing/verification CLI for AzeraFlasher .azfw bundles.

Bundle binary layout (little-endian):
  0x00 .. 0x07   magic[8]        = "AZFW1\\0\\0\\0"
  0x08 .. 0x27   key_fp[32]      = SHA-256(ed25519_pubkey[32])
  0x28 .. 0x2B   header_size     = 64 (0x40)
  0x2C .. 0x2F   flags           = bit 0: has_logo (1 if logo_size > 0 else 0)
  0x30 .. 0x33   cfg_size        = 512 (exact GFCB config sector size)
  0x34 .. 0x37   os_size         = OS NB0 image byte length (1..0x1A00000)
  0x38 .. 0x3B   logo_size       = optional BMP byte length (0 or 54..0x11FE00)
  0x3C .. 0x3F   reserved        = 0
  0x40 .. 0x23F  cfg_bytes       = 512-byte GFCB sector
  0x240 ..       os_bytes        = os_size bytes
  ...            logo_bytes      = logo_size bytes (if logo_size > 0)
  EOF-64 .. EOF  signature[64]   = Ed25519(sk, SHA-256(all preceding bytes))

CLI subcommands:
  keygen   Generate a new Ed25519 keypair (and optional C pubkey header).
  sign     Package & sign config + OS (+ optional logo) into a .azfw bundle.
  verify   Verify a .azfw bundle header, key fingerprint, SHA-256, and Ed25519 signature.
  selftest Verify the pure-Python Ed25519 implementation against RFC 8032 Section 7.1 vectors.
"""
from pathlib import Path
import argparse
import hashlib
import json
import os
import re
import struct
import sys

# ---- Bundle Format Constants ----
AZFW_MAGIC = b"AZFW1\x00\x00\x00"
AZFW_HEADER_SIZE = 64
AZFW_SIG_SIZE = 64
AZFW_HEADER_FMT = "<8s32sIIIIII"
assert struct.calcsize(AZFW_HEADER_FMT) == AZFW_HEADER_SIZE

AZ_SECTOR_SIZE = 512
AZ_MAX_OS_SPAN = 0x01A00000   # 26 MiB
AZ_LOGO_MAX_BYTES = 0x0011FE00

# ---- Pure-Python RFC 8032 Ed25519 (Curve25519 Twisted Edwards) ----
_P = (1 << 255) - 19
_L = (1 << 252) + 27742317777372353535851937790883648493
_D = (-121665 * pow(121666, _P - 2, _P)) % _P
_I = pow(2, (_P - 1) // 4, _P)  # sqrt(-1) mod p


def _sha512(data: bytes) -> bytes:
    return hashlib.sha512(data).digest()


def _recover_x(y: int, sign: int) -> int | None:
    if y >= _P:
        return None
    y2 = (y * y) % _P
    u = (y2 - 1) % _P
    v = (_D * y2 + 1) % _P
    x2 = (u * pow(v, _P - 2, _P)) % _P
    if x2 == 0:
        return None if sign else 0
    x = pow(x2, (_P + 3) // 8, _P)
    if (x * x - x2) % _P != 0:
        x = (x * _I) % _P
    if (x * x - x2) % _P != 0:
        return None
    if (x & 1) != sign:
        x = _P - x
    return x


_BY = (4 * pow(5, _P - 2, _P)) % _P
_BX = _recover_x(_BY, 0)
assert _BX is not None
_B = (_BX, _BY, 1, (_BX * _BY) % _P)
_ID = (0, 1, 1, 0)


def _pt_add(P: tuple[int, int, int, int], Q: tuple[int, int, int, int]) -> tuple[int, int, int, int]:
    X1, Y1, Z1, T1 = P
    X2, Y2, Z2, T2 = Q
    A = ((Y1 - X1) * (Y2 - X2)) % _P
    B = ((Y1 + X1) * (Y2 + X2)) % _P
    C = (2 * _D * T1 * T2) % _P
    D = (2 * Z1 * Z2) % _P
    E = (B - A) % _P
    F = (D - C) % _P
    G = (D + C) % _P
    H = (B + A) % _P
    return ((E * F) % _P, (G * H) % _P, (F * G) % _P, (E * H) % _P)


def _pt_mul(s: int, P: tuple[int, int, int, int]) -> tuple[int, int, int, int]:
    Q = _ID
    R = P
    while s > 0:
        if s & 1:
            Q = _pt_add(Q, R)
        R = _pt_add(R, R)
        s >>= 1
    return Q


def _pt_encode(P: tuple[int, int, int, int]) -> bytes:
    X, Y, Z, _ = P
    zi = pow(Z, _P - 2, _P)
    x = (X * zi) % _P
    y = (Y * zi) % _P
    out = bytearray(y.to_bytes(32, "little"))
    out[31] |= (x & 1) << 7
    return bytes(out)


def _pt_decode(b: bytes) -> tuple[int, int, int, int] | None:
    if len(b) != 32:
        return None
    y = int.from_bytes(b, "little") & ((1 << 255) - 1)
    sign = (b[31] >> 7) & 1
    x = _recover_x(y, sign)
    if x is None:
        return None
    return (x, y, 1, (x * y) % _P)


def _clamp_scalar(h_lo: bytes) -> int:
    a = bytearray(h_lo)
    a[0] &= 248
    a[31] &= 127
    a[31] |= 64
    return int.from_bytes(a, "little")


def ed25519_publickey(seed: bytes) -> bytes:
    if len(seed) != 32:
        raise ValueError(f"Ed25519 seed must be 32 bytes, got {len(seed)}")
    h = _sha512(seed)
    s = _clamp_scalar(h[:32])
    return _pt_encode(_pt_mul(s, _B))


def ed25519_sign(seed: bytes, msg: bytes) -> bytes:
    if len(seed) != 32:
        raise ValueError(f"Ed25519 seed must be 32 bytes, got {len(seed)}")
    h = _sha512(seed)
    s = _clamp_scalar(h[:32])
    prefix = h[32:]
    pk = _pt_encode(_pt_mul(s, _B))

    r = int.from_bytes(_sha512(prefix + msg), "little") % _L
    R_enc = _pt_encode(_pt_mul(r, _B))

    k = int.from_bytes(_sha512(R_enc + pk + msg), "little") % _L
    S = (r + k * s) % _L
    return R_enc + S.to_bytes(32, "little")


def ed25519_verify(sig: bytes, msg: bytes, pk: bytes) -> bool:
    if len(sig) != 64 or len(pk) != 32:
        return False
    R_enc = sig[:32]
    S = int.from_bytes(sig[32:], "little")
    if S >= _L:
        return False
    A = _pt_decode(pk)
    R = _pt_decode(R_enc)
    if A is None or R is None:
        return False
    k = int.from_bytes(_sha512(R_enc + pk + msg), "little") % _L
    lhs = _pt_mul(S, _B)
    rhs = _pt_add(R, _pt_mul(k, A))
    return _pt_encode(lhs) == _pt_encode(rhs)


def key_fingerprint(pubkey: bytes) -> bytes:
    if len(pubkey) != 32:
        raise ValueError("pubkey must be 32 bytes")
    return hashlib.sha256(pubkey).digest()


# ---- .azfw Bundle Construction & Verification ----

def build_azfw_bundle(
    cfg_bytes: bytes,
    os_bytes: bytes,
    seed: bytes,
    logo_bytes: bytes = b"",
    key_fp_override: bytes | None = None,
) -> bytes:
    if len(cfg_bytes) != AZ_SECTOR_SIZE:
        raise ValueError(f"config must be {AZ_SECTOR_SIZE} bytes, got {len(cfg_bytes)}")
    if not (1 <= len(os_bytes) <= AZ_MAX_OS_SPAN):
        raise ValueError(f"os_size out of bounds: {len(os_bytes)}")
    if logo_bytes and not (54 <= len(logo_bytes) <= AZ_LOGO_MAX_BYTES):
        raise ValueError(f"logo_size out of bounds: {len(logo_bytes)}")

    pub = ed25519_publickey(seed)
    fp = key_fp_override if key_fp_override is not None else key_fingerprint(pub)
    if len(fp) != 32:
        raise ValueError("key_fp must be 32 bytes")

    flags = 1 if logo_bytes else 0
    header = struct.pack(
        AZFW_HEADER_FMT,
        AZFW_MAGIC,
        fp,
        AZFW_HEADER_SIZE,
        flags,
        len(cfg_bytes),
        len(os_bytes),
        len(logo_bytes),
        0,
    )
    h = hashlib.sha256()
    h.update(header)
    h.update(cfg_bytes)
    h.update(os_bytes)
    if logo_bytes:
        h.update(logo_bytes)
    digest = h.digest()
    sig = ed25519_sign(seed, digest)
    return header + cfg_bytes + os_bytes + logo_bytes + sig


def verify_azfw_bundle_bytes(data: bytes, expected_pubkey: bytes) -> dict:
    if len(data) < AZFW_HEADER_SIZE + AZ_SECTOR_SIZE + AZFW_SIG_SIZE:
        raise ValueError(f"Bundle too small ({len(data)} bytes)")
    magic, fp, hdr_size, flags, cfg_size, os_size, logo_size, reserved = struct.unpack_from(
        AZFW_HEADER_FMT, data, 0
    )
    if magic != AZFW_MAGIC:
        raise ValueError(f"Bad AZFW magic: {magic!r}")
    if hdr_size != AZFW_HEADER_SIZE:
        raise ValueError(f"Unsupported header_size: {hdr_size}")
    if reserved != 0 or (flags & ~1) != 0:
        raise ValueError(f"Invalid header flags={flags:#x} reserved={reserved:#x}")
    if cfg_size != AZ_SECTOR_SIZE:
        raise ValueError(f"Invalid cfg_size: {cfg_size}")
    if not (1 <= os_size <= AZ_MAX_OS_SPAN):
        raise ValueError(f"Invalid os_size: {os_size}")
    if logo_size != 0 and not (54 <= logo_size <= AZ_LOGO_MAX_BYTES):
        raise ValueError(f"Invalid logo_size: {logo_size}")
    if bool(flags & 1) != (logo_size > 0):
        raise ValueError(f"Header logo flag mismatch: flags={flags:#x}, logo_size={logo_size}")

    expected_total = hdr_size + cfg_size + os_size + logo_size + AZFW_SIG_SIZE
    if len(data) != expected_total:
        raise ValueError(f"Bundle size mismatch: actual={len(data)} expected={expected_total}")

    expected_fp = key_fingerprint(expected_pubkey)
    if fp != expected_fp:
        raise ValueError(
            f"Key fingerprint mismatch: bundle={fp.hex()} expected={expected_fp.hex()}"
        )

    body_end = expected_total - AZFW_SIG_SIZE
    digest = hashlib.sha256(data[:body_end]).digest()
    sig = data[body_end:]
    if not ed25519_verify(sig, digest, expected_pubkey):
        raise ValueError("Ed25519 signature verification FAILED")

    return {
        "valid": True,
        "key_fp": fp.hex(),
        "cfg_size": cfg_size,
        "os_size": os_size,
        "logo_size": logo_size,
        "body_sha256": digest.hex(),
        "signature_hex": sig.hex(),
    }


def format_pubkey_header(pubkey: bytes, label: str = "dev-test") -> str:
    fp = key_fingerprint(pubkey)

    def fmt_arr(b: bytes) -> str:
        lines = []
        for i in range(0, len(b), 8):
            chunk = ", ".join(f"0x{x:02x}" for x in b[i : i + 8])
            lines.append(f"    {chunk}" + ("," if i + 8 < len(b) else ""))
        return "\n".join(lines)

    return f"""/* AzeraFlasher Ed25519 Signing Public Key Header (generated by sign_firmware.py).
 *
 * Key label:       {label}
 * Key fingerprint: {fp.hex()}
 *
 * NOTE: Replace with a hardware-backed / offline production key via
 * `python sign_firmware.py keygen --header azfw_pubkey.h` before production release.
 */
#ifndef AZERA_AZFW_PUBKEY_H
#define AZERA_AZFW_PUBKEY_H

static const U8 AZFW_SIGNING_PUBKEY[32] = {{
{fmt_arr(pubkey)}
}};

static const U8 AZFW_SIGNING_KEY_FP[32] = {{
{fmt_arr(fp)}
}};

#endif /* AZERA_AZFW_PUBKEY_H */
"""


def parse_pubkey_header(path: Path) -> bytes:
    txt = path.read_text(encoding="utf-8")
    m = re.search(r"AZFW_SIGNING_PUBKEY\s*\[\s*32\s*\]\s*=\s*\{([^}]+)\}", txt, re.S)
    if not m:
        raise ValueError(f"Could not find AZFW_SIGNING_PUBKEY[32] in {path}")
    vals = [int(x, 0) for x in re.findall(r"0x[0-9a-fA-F]+|\d+", m.group(1))]
    if len(vals) != 32:
        raise ValueError(f"Expected 32 bytes in AZFW_SIGNING_PUBKEY, got {len(vals)}")
    return bytes(vals)


def _load_key_seed(path: Path) -> bytes:
    raw = path.read_text(encoding="utf-8").strip()
    if raw.startswith("{"):
        obj = json.loads(raw)
        return bytes.fromhex(obj["seed_hex"])
    return bytes.fromhex(raw)


def _load_pubkey(pubkey_path: Path | None, key_path: Path | None, header_path: Path | None) -> bytes:
    if header_path is not None:
        return parse_pubkey_header(header_path)
    if pubkey_path is not None:
        raw = pubkey_path.read_text(encoding="utf-8").strip()
        if raw.startswith("{"):
            return bytes.fromhex(json.loads(raw)["pubkey_hex"])
        return bytes.fromhex(raw)
    if key_path is not None:
        return ed25519_publickey(_load_key_seed(key_path))
    raise ValueError("Must specify --pubkey, --key, or --header")


def ed25519_selftest_rfc8032() -> None:
    """Verify pure-Python Ed25519 against official RFC 8032 Section 7.1 Test Vectors 1-3."""
    vectors = [
        # Test 1 (empty message)
        (
            "9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60",
            "d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a",
            "",
            "e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e06522490155"
            "5fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b",
        ),
        # Test 2 (1-byte message 0x72)
        (
            "4ccd089b28ff96da9db6c346ec114e0f5b8a319f35aba624da8cf6ed4fb8a6fb",
            "3d4017c3e843895a92b70aa74d1b7ebc9c982ccf2ec4968cc0cd55f12af4660c",
            "72",
            "92a009a9f0d4cab8720e820b5f642540a2b27b5416503f8fb3762223ebdb69da"
            "085ac1e43e15996e458f3613d0f11d8c387b2eaeb4302aeeb00d291612bb0c00",
        ),
        # Test 3 (2-byte message 0xaf82)
        (
            "c5aa8df43f9f837bedb7442f31dcb7b166d38535076f094b85ce3a2e0b4458f7",
            "fc51cd8e6218a1a38da47ed00230f0580816ed13ba3303ac5deb911548908025",
            "af82",
            "6291d657deec24024827e69c3abe01a30ce548a284743a445e3680d7db5ac3ac"
            "18ff9b538d16f290ae67f760984dc6594a7c15e9716ed28dc027beceea1ec40a",
        ),
    ]
    for idx, (sk_h, pk_h, msg_h, sig_h) in enumerate(vectors, 1):
        sk = bytes.fromhex(sk_h)
        pk = bytes.fromhex(pk_h)
        msg = bytes.fromhex(msg_h)
        expected_sig = bytes.fromhex(sig_h)
        got_pk = ed25519_publickey(sk)
        assert got_pk == pk, f"RFC8032 vec {idx} pubkey mismatch"
        got_sig = ed25519_sign(sk, msg)
        assert got_sig == expected_sig, f"RFC8032 vec {idx} sig mismatch"
        assert ed25519_verify(got_sig, msg, pk), f"RFC8032 vec {idx} verify failed"
        bad_sig = bytearray(got_sig)
        bad_sig[0] ^= 1
        assert not ed25519_verify(bytes(bad_sig), msg, pk), f"RFC8032 vec {idx} accepted bad sig"


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description="AzeraFlasher .azfw Ed25519 bundle tool")
    sub = ap.add_subparsers(dest="cmd", required=True)

    p_gen = sub.add_parser("keygen", help="Generate Ed25519 keypair and optional C header")
    p_gen.add_argument("--seed-hex", help="Optional 32-byte hex seed (default: os.urandom(32))")
    p_gen.add_argument("--out-key", type=Path, help="Output JSON private+public key file")
    p_gen.add_argument("--out-pub", type=Path, help="Output hex public key file")
    p_gen.add_argument("--header", type=Path, help="Output C header (azfw_pubkey.h)")
    p_gen.add_argument("--label", default="dev-test", help="Key label comment for C header")

    p_sign = sub.add_parser("sign", help="Create and sign a .azfw firmware bundle")
    p_sign.add_argument("--key", type=Path, required=True, help="Private key JSON or hex file")
    p_sign.add_argument("--config", type=Path, required=True, help="512-byte GFCB config file")
    p_sign.add_argument("--os", type=Path, required=True, help="OS NB0 image file")
    p_sign.add_argument("--logo", type=Path, help="Optional BMP boot logo file")
    p_sign.add_argument("--out", type=Path, required=True, help="Output .azfw bundle path")

    p_ver = sub.add_parser("verify", help="Verify a .azfw firmware bundle")
    p_ver.add_argument("--bundle", type=Path, required=True, help=".azfw bundle file")
    grp = p_ver.add_mutually_exclusive_group(required=True)
    grp.add_argument("--pubkey", type=Path, help="Public key hex or JSON file")
    grp.add_argument("--key", type=Path, help="Private key JSON or hex file (derives pubkey)")
    grp.add_argument("--header", type=Path, help="C header containing AZFW_SIGNING_PUBKEY[32]")

    sub.add_parser("selftest", help="Run RFC 8032 Section 7.1 Ed25519 self-tests")

    args = ap.parse_args(argv)

    if args.cmd == "selftest":
        ed25519_selftest_rfc8032()
        print("PASS: RFC 8032 Section 7.1 Ed25519 vectors 1-3 verified.")
        return 0

    if args.cmd == "keygen":
        seed = bytes.fromhex(args.seed_hex) if args.seed_hex else os.urandom(32)
        pub = ed25519_publickey(seed)
        fp = key_fingerprint(pub)
        info = {
            "label": args.label,
            "seed_hex": seed.hex(),
            "pubkey_hex": pub.hex(),
            "key_fp_hex": fp.hex(),
        }
        if args.out_key:
            args.out_key.write_text(json.dumps(info, indent=2) + "\n", encoding="utf-8")
        if args.out_pub:
            args.out_pub.write_text(pub.hex() + "\n", encoding="utf-8")
        if args.header:
            args.header.write_text(format_pubkey_header(pub, label=args.label), encoding="utf-8")
        print(json.dumps({"label": args.label, "pubkey_hex": pub.hex(), "key_fp_hex": fp.hex()}, indent=2))
        return 0

    if args.cmd == "sign":
        seed = _load_key_seed(args.key)
        cfg = args.config.read_bytes()
        os_img = args.os.read_bytes()
        logo = args.logo.read_bytes() if args.logo else b""
        bundle = build_azfw_bundle(cfg, os_img, seed, logo_bytes=logo)
        args.out.write_bytes(bundle)
        pub = ed25519_publickey(seed)
        summary = verify_azfw_bundle_bytes(bundle, pub)
        summary["file"] = str(args.out)
        summary["bytes"] = len(bundle)
        print(json.dumps(summary, indent=2))
        return 0

    if args.cmd == "verify":
        pub = _load_pubkey(args.pubkey, args.key, args.header)
        data = args.bundle.read_bytes()
        try:
            summary = verify_azfw_bundle_bytes(data, pub)
        except ValueError as exc:
            print(f"FAIL: {exc}", file=sys.stderr)
            return 1
        summary["file"] = str(args.bundle)
        summary["bytes"] = len(data)
        print(json.dumps(summary, indent=2))
        return 0

    return 2


if __name__ == "__main__":
    raise SystemExit(main())

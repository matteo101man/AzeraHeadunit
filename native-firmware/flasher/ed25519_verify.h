/* Freestanding C99 Ed25519 Signature Verifier (RFC 8032 / TweetNaCl).
 *
 * Adapted from TweetNaCl (public domain: Bernstein, van Gastel, Janssen,
 * Lange, Schwabe, Smetsers) and aligned with usb-sky-menu/source-replacement/
 * install/update.h. Zero libc/libgcc dependencies; compiles cleanly under
 * Zig/Clang ARMv7 Cortex-A8 -O2 -Wall -Wextra.
 */
#ifndef AZERA_ED25519_VERIFY_H
#define AZERA_ED25519_VERIFY_H

#ifndef AZERA_FLASHER_CORE_H
typedef unsigned char      U8;
typedef unsigned int       U32;
typedef unsigned long long U64;
#endif

/* ---- Compact SHA-512 (for Ed25519 short inputs: R || pk || msg, n <= 239) ---- */
static const U64 ed_k512[80] = {
    0x428a2f98d728ae22ull, 0x7137449123ef65cdull, 0xb5c0fbcfec4d3b2full, 0xe9b5dba58189dbbcull,
    0x3956c25bf348b538ull, 0x59f111f1b605d019ull, 0x923f82a4af194f9bull, 0xab1c5ed5da6d8118ull,
    0xd807aa98a3030242ull, 0x12835b0145706fbeull, 0x243185be4ee4b28cull, 0x550c7dc3d5ffb4e2ull,
    0x72be5d74f27b896full, 0x80deb1fe3b1696b1ull, 0x9bdc06a725c71235ull, 0xc19bf174cf692694ull,
    0xe49b69c19ef14ad2ull, 0xefbe4786384f25e3ull, 0x0fc19dc68b8cd5b5ull, 0x240ca1cc77ac9c65ull,
    0x2de92c6f592b0275ull, 0x4a7484aa6ea6e483ull, 0x5cb0a9dcbd41fbd4ull, 0x76f988da831153b5ull,
    0x983e5152ee66dfabull, 0xa831c66d2db43210ull, 0xb00327c898fb213full, 0xbf597fc7beef0ee4ull,
    0xc6e00bf33da88fc2ull, 0xd5a79147930aa725ull, 0x06ca6351e003826full, 0x142929670a0e6e70ull,
    0x27b70a8546d22ffcull, 0x2e1b21385c26c926ull, 0x4d2c6dfc5ac42aedull, 0x53380d139d95b3dfull,
    0x650a73548baf63deull, 0x766a0abb3c77b2a8ull, 0x81c2c92e47edaee6ull, 0x92722c851482353bull,
    0xa2bfe8a14cf10364ull, 0xa81a664bbc423001ull, 0xc24b8b70d0f89791ull, 0xc76c51a30654be30ull,
    0xd192e819d6ef5218ull, 0xd69906245565a910ull, 0xf40e35855771202aull, 0x106aa07032bbd1b8ull,
    0x19a4c116b8d2d0c8ull, 0x1e376c085141ab53ull, 0x2748774cdf8eeb99ull, 0x34b0bcb5e19b48a8ull,
    0x391c0cb3c5c95a63ull, 0x4ed8aa4ae3418acbull, 0x5b9cca4f7763e373ull, 0x682e6ff3d6b2b8a3ull,
    0x748f82ee5defb2fcull, 0x78a5636f43172f60ull, 0x84c87814a1f0ab72ull, 0x8cc702081a6439ecull,
    0x90befffa23631e28ull, 0xa4506cebde82bde9ull, 0xbef9a3f7b2c67915ull, 0xc67178f2e372532bull,
    0xca273eceea26619cull, 0xd186b8c721c0c207ull, 0xeada7dd6cde0eb1eull, 0xf57d4f7fee6ed178ull,
    0x06f067aa72176fbaull, 0x0a637dc5a2c898a6ull, 0x113f9804bef90daeull, 0x1b710b35131c471bull,
    0x28db77f523047d84ull, 0x32caab7b40c72493ull, 0x3c9ebe0a15c9bebcull, 0x431d67c49c100d4cull,
    0x4cc5d4becb3e42b6ull, 0x597f299cfc657e2aull, 0x5fcb6fab3ad6faecull, 0x6c44198c4a475817ull
};

static inline U64 ed_rotr64(U64 x, U32 n) {
    return (x >> n) | (x << (64u - n));
}

static inline void ed_wr_be64(U8 out[8], U64 v) {
    U32 hi = (U32)(v >> 32);
    U32 lo = (U32)(v & 0xFFFFFFFFu);
    out[0] = (U8)(hi >> 24); out[1] = (U8)(hi >> 16);
    out[2] = (U8)(hi >> 8);  out[3] = (U8)(hi);
    out[4] = (U8)(lo >> 24); out[5] = (U8)(lo >> 16);
    out[6] = (U8)(lo >> 8);  out[7] = (U8)(lo);
}

static inline U64 ed_rd_be64(const U8 p[8]) {
    U32 hi = ((U32)p[0] << 24) | ((U32)p[1] << 16) | ((U32)p[2] << 8) | (U32)p[3];
    U32 lo = ((U32)p[4] << 24) | ((U32)p[5] << 16) | ((U32)p[6] << 8) | (U32)p[7];
    return ((U64)hi << 32) | (U64)lo;
}

static void ed_sha512_block(U64 h[8], const U8 *blk) {
    U64 w[80], a, b, c, d, e, f, g, hh, t1, t2;
    U32 i;

    for (i = 0; i < 16u; i++) {
        w[i] = ed_rd_be64(blk + i * 8u);
    }
    for (i = 16u; i < 80u; i++) {
        U64 s0 = ed_rotr64(w[i - 15u], 1u) ^ ed_rotr64(w[i - 15u], 8u) ^ (w[i - 15u] >> 7);
        U64 s1 = ed_rotr64(w[i - 2u], 19u) ^ ed_rotr64(w[i - 2u], 61u) ^ (w[i - 2u] >> 6);
        w[i] = w[i - 16u] + s0 + w[i - 7u] + s1;
    }

    a = h[0]; b = h[1]; c = h[2]; d = h[3];
    e = h[4]; f = h[5]; g = h[6]; hh = h[7];

    for (i = 0; i < 80u; i++) {
        t1 = hh + (ed_rotr64(e, 14u) ^ ed_rotr64(e, 18u) ^ ed_rotr64(e, 41u))
                + ((e & f) ^ ((~e) & g)) + ed_k512[i] + w[i];
        t2 = (ed_rotr64(a, 28u) ^ ed_rotr64(a, 34u) ^ ed_rotr64(a, 39u))
                + ((a & b) ^ (a & c) ^ (b & c));
        hh = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }

    h[0] += a; h[1] += b; h[2] += c; h[3] += d;
    h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
}

static int ed_sha512_short(const U8 *m, U32 n, U8 out[64]) {
    static const U64 iv[8] = {
        0x6a09e667f3bcc908ull, 0xbb67ae8584caa73bull,
        0x3c6ef372fe94f82bull, 0xa54ff53a5f1d36f1ull,
        0x510e527fade682d1ull, 0x9b05688c2b3e6c1full,
        0x1f83d9abfb41bd6bull, 0x5be0cd19137e2179ull
    };
    U8 pad[256];
    U64 h[8];
    U32 i, total;

    if (n > 239u) return 0;
    total = ((n + 17u + 127u) / 128u) * 128u;
    for (i = 0; i < sizeof(pad); i++) pad[i] = 0;
    for (i = 0; i < n; i++) pad[i] = m[i];
    pad[n] = 0x80u;
    ed_wr_be64(pad + total - 8u, (U64)n * 8ull);

    for (i = 0; i < 8u; i++) h[i] = iv[i];
    for (i = 0; i < total; i += 128u) ed_sha512_block(h, pad + i);
    for (i = 0; i < 8u; i++) ed_wr_be64(out + i * 8u, h[i]);
    return 1;
}

/* ---- Ed25519 Curve25519 Field & Group Operations (TweetNaCl) ---- */
typedef long long ed_i64;
typedef ed_i64 ed_gf[16];

static const ed_gf ed_gf0 = {0};
static const ed_gf ed_gf1 = {1};
static const ed_gf ed_D = {
    0x78a3, 0x1359, 0x4dca, 0x75eb, 0xd8ab, 0x4141, 0x0a4d, 0x0070,
    0xe898, 0x7779, 0x4079, 0x8cc7, 0xfe73, 0x2b6f, 0x6cee, 0x5203
};
static const ed_gf ed_D2 = {
    0xf159, 0x26b2, 0x9b94, 0xebd6, 0xb156, 0x8283, 0x149a, 0x00e0,
    0xd130, 0xeef3, 0x80f2, 0x198e, 0xfce7, 0x56df, 0xd9dc, 0x2406
};
static const ed_gf ed_X = {
    0xd51a, 0x8f25, 0x2d60, 0xc956, 0xa7b2, 0x9525, 0xc760, 0x692c,
    0xdc5c, 0xfdd6, 0xe231, 0xc0a4, 0x53fe, 0xcd6e, 0x36d3, 0x2169
};
static const ed_gf ed_Y = {
    0x6658, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666,
    0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666
};
static const ed_gf ed_I = {
    0xa0b0, 0x4a0e, 0x1b27, 0xc4ee, 0xe478, 0xad2f, 0x1806, 0x2f43,
    0xd7a7, 0x3dfb, 0x0099, 0x2b4d, 0xdf0b, 0x4fc1, 0x2480, 0x2b83
};

static const U8 ed_L_bytes[32] = {
    0xed, 0xd3, 0xf5, 0x5c, 0x1a, 0x63, 0x12, 0x58,
    0xd6, 0x9c, 0xf7, 0xa2, 0xde, 0xf9, 0xde, 0x14,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10
};

static int ed_ct_eq32(const U8 a[32], const U8 b[32]) {
    U32 diff = 0, i;
    for (i = 0; i < 32u; i++) diff |= (U32)(a[i] ^ b[i]);
    return diff == 0u;
}

static void ed_set(ed_gf r, const ed_gf a) {
    int i;
    for (i = 0; i < 16; i++) r[i] = a[i];
}

static void ed_car(ed_gf o) {
    int i;
    ed_i64 c;
    for (i = 0; i < 16; i++) {
        o[i] += (1LL << 16);
        c = o[i] >> 16;
        o[(i + 1) * (i < 15)] += c - 1 + 37 * (c - 1) * (i == 15);
        o[i] -= c << 16;
    }
}

static void ed_sel(ed_gf p, ed_gf q, int b) {
    ed_i64 t, c = ~(ed_i64)(b - 1);
    int i;
    for (i = 0; i < 16; i++) {
        t = c & (p[i] ^ q[i]);
        p[i] ^= t;
        q[i] ^= t;
    }
}

static void ed_pack25519(U8 *o, const ed_gf n) {
    int i, j, b;
    ed_gf m, t;
    for (i = 0; i < 16; i++) t[i] = n[i];
    ed_car(t);
    ed_car(t);
    ed_car(t);
    for (j = 0; j < 2; j++) {
        m[0] = t[0] - 0xffed;
        for (i = 1; i < 15; i++) {
            m[i] = t[i] - 0xffff - ((m[i - 1] >> 16) & 1);
            m[i - 1] &= 0xffff;
        }
        m[15] = t[15] - 0x7fff - ((m[14] >> 16) & 1);
        b = (int)((m[15] >> 16) & 1);
        m[14] &= 0xffff;
        ed_sel(t, m, 1 - b);
    }
    for (i = 0; i < 16; i++) {
        o[2 * i]     = (U8)(t[i] & 0xff);
        o[2 * i + 1] = (U8)(t[i] >> 8);
    }
}

static int ed_neq(const ed_gf a, const ed_gf b) {
    U8 c[32], d[32];
    ed_pack25519(c, a);
    ed_pack25519(d, b);
    return !ed_ct_eq32(c, d);
}

static U8 ed_par(const ed_gf a) {
    U8 d[32];
    ed_pack25519(d, a);
    return (U8)(d[0] & 1u);
}

static void ed_unpack25519(ed_gf o, const U8 *n) {
    int i;
    for (i = 0; i < 16; i++) {
        o[i] = (ed_i64)n[2 * i] + ((ed_i64)n[2 * i + 1] << 8);
    }
    o[15] &= 0x7fff;
}

static void ed_A(ed_gf o, const ed_gf a, const ed_gf b) {
    int i;
    for (i = 0; i < 16; i++) o[i] = a[i] + b[i];
}

static void ed_Z(ed_gf o, const ed_gf a, const ed_gf b) {
    int i;
    for (i = 0; i < 16; i++) o[i] = a[i] - b[i];
}

static void ed_M(ed_gf o, const ed_gf a, const ed_gf b) {
    ed_i64 t[31];
    int i, j;
    for (i = 0; i < 31; i++) t[i] = 0;
    for (i = 0; i < 16; i++) {
        for (j = 0; j < 16; j++) {
            t[i + j] += a[i] * b[j];
        }
    }
    for (i = 0; i < 15; i++) t[i] += 38 * t[i + 16];
    for (i = 0; i < 16; i++) o[i] = t[i];
    ed_car(o);
    ed_car(o);
}

static void ed_S(ed_gf o, const ed_gf a) {
    ed_M(o, a, a);
}

static void ed_inv(ed_gf o, const ed_gf i) {
    ed_gf c;
    int a;
    ed_set(c, i);
    for (a = 253; a >= 0; a--) {
        ed_S(c, c);
        if (a != 2 && a != 4) ed_M(c, c, i);
    }
    ed_set(o, c);
}

static void ed_pow2523(ed_gf o, const ed_gf i) {
    ed_gf c;
    int a;
    ed_set(c, i);
    for (a = 250; a >= 0; a--) {
        ed_S(c, c);
        if (a != 1) ed_M(c, c, i);
    }
    ed_set(o, c);
}

static void ed_add(ed_gf p[4], ed_gf q[4]) {
    ed_gf a, b, c, d, t, e, f, g, h;
    ed_Z(a, p[1], p[0]); ed_Z(t, q[1], q[0]); ed_M(a, a, t);
    ed_A(b, p[0], p[1]); ed_A(t, q[0], q[1]); ed_M(b, b, t);
    ed_M(c, p[3], q[3]); ed_M(c, c, ed_D2);
    ed_M(d, p[2], q[2]); ed_A(d, d, d);
    ed_Z(e, b, a); ed_Z(f, d, c); ed_A(g, d, c); ed_A(h, b, a);
    ed_M(p[0], e, f); ed_M(p[1], h, g); ed_M(p[2], g, f); ed_M(p[3], e, h);
}

static void ed_cswap(ed_gf p[4], ed_gf q[4], U8 b) {
    int i;
    for (i = 0; i < 4; i++) ed_sel(p[i], q[i], (int)b);
}

static void ed_packpt(U8 *r, ed_gf p[4]) {
    ed_gf tx, ty, zi;
    ed_inv(zi, p[2]);
    ed_M(tx, p[0], zi);
    ed_M(ty, p[1], zi);
    ed_pack25519(r, ty);
    r[31] ^= (U8)(ed_par(tx) << 7);
}

static void ed_scalarmult(ed_gf p[4], ed_gf q[4], const U8 *s) {
    int i;
    ed_set(p[0], ed_gf0);
    ed_set(p[1], ed_gf1);
    ed_set(p[2], ed_gf1);
    ed_set(p[3], ed_gf0);
    for (i = 255; i >= 0; --i) {
        U8 b = (U8)((s[i / 8] >> (i & 7)) & 1);
        ed_cswap(p, q, b);
        ed_add(q, p);
        ed_add(p, p);
        ed_cswap(p, q, b);
    }
}

static void ed_scalarbase(ed_gf p[4], const U8 *s) {
    ed_gf q[4];
    ed_set(q[0], ed_X);
    ed_set(q[1], ed_Y);
    ed_set(q[2], ed_gf1);
    ed_M(q[3], ed_X, ed_Y);
    ed_scalarmult(p, q, s);
}

static void ed_modL(U8 *r, ed_i64 x[64]) {
    ed_i64 carry;
    int i, j;
    for (i = 63; i >= 32; --i) {
        carry = 0;
        for (j = i - 32; j < i - 12; ++j) {
            x[j] += carry - 16 * x[i] * (ed_i64)ed_L_bytes[j - (i - 32)];
            carry = (x[j] + 128) >> 8;
            x[j] -= carry << 8;
        }
        x[j] += carry;
        x[i] = 0;
    }
    carry = 0;
    for (j = 0; j < 32; j++) {
        x[j] += carry - (x[31] >> 4) * (ed_i64)ed_L_bytes[j];
        carry = x[j] >> 8;
        x[j] &= 255;
    }
    for (j = 0; j < 32; j++) x[j] -= carry * (ed_i64)ed_L_bytes[j];
    for (i = 0; i < 32; i++) {
        x[i + 1] += x[i] >> 8;
        r[i] = (U8)(x[i] & 255);
    }
}

static void ed_reduce(U8 *r) {
    ed_i64 x[64];
    int i;
    for (i = 0; i < 64; i++) x[i] = (ed_i64)r[i];
    for (i = 0; i < 64; i++) r[i] = 0;
    ed_modL(r, x);
}

static int ed_unpackneg(ed_gf r[4], const U8 p[32]) {
    ed_gf t, chk, num, den, den2, den4, den6;
    ed_set(r[2], ed_gf1);
    ed_unpack25519(r[1], p);
    ed_S(num, r[1]);
    ed_M(den, num, ed_D);
    ed_Z(num, num, r[2]);
    ed_A(den, r[2], den);
    ed_S(den2, den);
    ed_S(den4, den2);
    ed_M(den6, den4, den2);
    ed_M(t, den6, num);
    ed_M(t, t, den);
    ed_pow2523(t, t);
    ed_M(t, t, num);
    ed_M(t, t, den);
    ed_M(t, t, den);
    ed_M(r[0], t, den);
    ed_S(chk, r[0]);
    ed_M(chk, chk, den);
    if (ed_neq(chk, num)) ed_M(r[0], r[0], ed_I);
    ed_S(chk, r[0]);
    ed_M(chk, chk, den);
    if (ed_neq(chk, num)) return -1;
    if (ed_par(r[0]) == (p[31] >> 7)) ed_Z(r[0], ed_gf0, r[0]);
    ed_M(r[3], r[0], r[1]);
    return 0;
}

/* Strict RFC 8032 canonical S < L check (little-endian 32-byte scalar). */
static int ed_scalar_lt_L(const U8 s[32]) {
    int i;
    for (i = 31; i >= 0; --i) {
        if (s[i] < ed_L_bytes[i]) return 1;
        if (s[i] > ed_L_bytes[i]) return 0;
    }
    return 0; /* s == L is NOT canonical */
}

/* Returns 1 if sig[64] is a valid RFC 8032 Ed25519 signature of msg[0..n) by pk[32]. */
static int ed25519_verify(const U8 sig[64], const U8 *msg, U32 n, const U8 pk[32]) {
    U8 buf[128 + 64], h[64], t[32];
    ed_gf p[4], q[4];
    U32 i;

    if (n > 64u) return 0;
    if (!ed_scalar_lt_L(sig + 32u)) return 0;
    if (ed_unpackneg(q, pk) != 0) return 0;

    for (i = 0; i < 32u; i++) buf[i] = sig[i];
    for (i = 0; i < 32u; i++) buf[32u + i] = pk[i];
    for (i = 0; i < n; i++)   buf[64u + i] = msg[i];

    if (!ed_sha512_short(buf, 64u + n, h)) return 0;
    ed_reduce(h);

    ed_scalarmult(p, q, h);
    ed_scalarbase(q, sig + 32u);
    ed_add(p, q);
    ed_packpt(t, p);

    return ed_ct_eq32(sig, t);
}

#endif /* AZERA_ED25519_VERIFY_H */

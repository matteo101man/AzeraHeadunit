/* Azera emulator patch (applied by iphone-passthrough/build_host.py to
   cerf/jit/arm/arm_media_space_decoder.cpp): the ARMv6 media instructions this
   JIT had left as "unimplemented" -- USAT, USAT16/SSAT16, PKH, SEL, the
   parallel add/subtract family, SXTAx/UXTAx (+16 forms), USAD8/USADA8 and
   SDIV/UDIV -- run through one C interpreter helper. FFmpeg's H.264 decoder
   compiled for the head unit's Cortex-A8 uses all of them; the real CPU
   executes them natively. Semantics: ARM DDI 0406C.c chapter A8. */
#include <cstddef>
#include "../x86_emit.h"
#include "../x86_emit_alu.h"

namespace azera_media {

inline uint32_t R(ArmCpuState* s, uint32_t n) { return s->gprs[n & 15u]; }
inline void SetGe(ArmCpuState* s, uint32_t ge) { s->cpsr.word = (s->cpsr.word & ~0x000F0000u) | ((ge & 0xFu) << 16); }
inline uint32_t Ge(ArmCpuState* s) { return (s->cpsr.word >> 16) & 0xFu; }
inline void SetQ(ArmCpuState* s) { s->cpsr.word |= 1u << 27; }
inline uint32_t Ror(uint32_t v, uint32_t r) { r &= 31u; return r ? (v >> r) | (v << (32u - r)) : v; }

/* Clamp a signed value to N-bit unsigned/signed range (UnsignedSatQ / SignedSatQ, A2-44). */
inline int64_t SatU(int64_t v, uint32_t n, bool* sat) {
    const int64_t hi = (n >= 32u) ? 0xFFFFFFFFll : ((1ll << n) - 1);
    if (v > hi) { *sat = true; return hi; } if (v < 0) { *sat = true; return 0; } return v;
}
inline int64_t SatS(int64_t v, uint32_t n, bool* sat) {
    const int64_t hi = (1ll << (n - 1)) - 1, lo = -(1ll << (n - 1));
    if (v > hi) { *sat = true; return hi; } if (v < lo) { *sat = true; return lo; } return v;
}

/* A5.4.1/A5.4.2 parallel addition and subtraction (signed and unsigned). */
void ParallelAddSub(ArmCpuState* s, uint32_t w) {
    const bool u = (w >> 22) & 1u; const uint32_t kind = (w >> 20) & 3u, op2 = (w >> 5) & 7u;
    const uint32_t a = R(s, w >> 16), b = R(s, w), rd = (w >> 12) & 15u;
    const bool bytes = op2 >= 4u; const uint32_t lanes = bytes ? 4u : 2u, bits = bytes ? 8u : 16u, mask = (1u << bits) - 1u;
    uint32_t out = 0, ge = 0;
    for (uint32_t i = 0; i < lanes; i++) {
        /* ASX: lane0 = a0 - b1, lane1 = a1 + b0; SAX: lane0 = a0 + b1, lane1 = a1 - b0. */
        uint32_t bi = i; bool sub;
        switch (op2) {
        case 0: case 4: sub = false; break;              /* ADD16 / ADD8 */
        case 3: case 7: sub = true; break;               /* SUB16 / SUB8 */
        case 1: bi = 1u - i; sub = (i == 0); break;      /* ASX */
        default: bi = 1u - i; sub = (i == 1); break;     /* SAX (op2 2) */
        }
        uint32_t ra = (a >> (i * bits)) & mask, rb = (b >> (bi * bits)) & mask;
        int64_t x = u ? (int64_t)ra : (int64_t)(int32_t)(ra << (32u - bits)) >> (32u - bits);
        int64_t y = u ? (int64_t)rb : (int64_t)(int32_t)(rb << (32u - bits)) >> (32u - bits);
        int64_t r = sub ? x - y : x + y;
        bool sat = false;
        if (kind == 1u) {        /* S/U: GE per lane */
            const bool g = u ? (sub ? r >= 0 : r >= (1ll << bits)) : r >= 0;
            if (g) ge |= (bytes ? 1u : 3u) << (i * (bytes ? 1u : 2u));
        } else if (kind == 2u) { /* Q/UQ: saturate, no flags */
            r = u ? SatU(r, bits, &sat) : SatS(r, bits, &sat);
        } else {                 /* SH/UH: halve */
            r >>= 1;
        }
        out |= ((uint32_t)r & mask) << (i * bits);
    }
    if (kind == 1u) SetGe(s, ge);
    s->gprs[rd] = out;
}

void Helper(ArmCpuState* s, uint32_t w) {
    const uint32_t op1 = (w >> 20) & 0x1Fu, op2 = (w >> 5) & 7u, rd = (w >> 12) & 15u;
    if ((op1 & 0x18u) == 0x00u) { ParallelAddSub(s, w); return; }
    if ((op1 & 0x18u) == 0x08u) {
        const uint32_t f1 = op1 & 7u;
        if ((op2 & 1u) == 0u) {
            if (f1 == 0u) {                                   /* PKHBT / PKHTB, A8.8.125 */
                const uint32_t imm5 = (w >> 7) & 31u, m = R(s, w), n = R(s, w >> 16);
                if ((w >> 6) & 1u) { const uint32_t sh = (uint32_t)((int32_t)m >> (imm5 ? imm5 : 31u)); s->gprs[rd] = (n & 0xFFFF0000u) | (sh & 0xFFFFu); }
                else s->gprs[rd] = ((m << imm5) & 0xFFFF0000u) | (n & 0xFFFFu);
                return;
            }
            /* USAT A8.8.266 (SSAT stays on the native x86 path) */
            const uint32_t sat_to = (w >> 16) & 31u, imm5 = (w >> 7) & 31u; const int32_t v = (int32_t)R(s, w);
            const int64_t op = ((w >> 6) & 1u) ? (int64_t)(v >> (imm5 ? imm5 : 31u)) : (int64_t)(int32_t)((uint32_t)v << imm5);
            bool sat = false; const int64_t r = SatU(op, sat_to, &sat); if (sat) SetQ(s);
            s->gprs[rd] = (uint32_t)r; return;
        }
        if (op2 == 1u && (f1 == 2u || f1 == 6u)) {            /* SSAT16 A8.8.194 / USAT16 A8.8.267 */
            const uint32_t imm = (w >> 16) & 15u, v = R(s, w); uint32_t out = 0; bool sat = false;
            for (uint32_t i = 0; i < 2u; i++) {
                const int64_t h = (int16_t)(v >> (16u * i));
                const int64_t r = (f1 == 6u) ? SatU(h, imm, &sat) : SatS(h, imm + 1u, &sat);
                out |= ((uint32_t)r & 0xFFFFu) << (16u * i);
            }
            if (sat) SetQ(s); s->gprs[rd] = out; return;
        }
        if (op2 == 5u && f1 == 0u) {                          /* SEL A8.8.172 */
            const uint32_t n = R(s, w >> 16), m = R(s, w), ge = Ge(s); uint32_t out = 0;
            for (uint32_t i = 0; i < 4u; i++) out |= (((ge >> i) & 1u) ? n : m) & (0xFFu << (8u * i));
            s->gprs[rd] = out; return;
        }
        if (op2 == 3u) {                                      /* SXTAx / UXTAx (+16, and the A==1111 forms) */
            const uint32_t a = (w >> 16) & 15u, v = Ror(R(s, w), ((w >> 10) & 3u) * 8u), base = (a == 15u) ? 0u : R(s, a);
            uint32_t r;
            switch (f1) {
            case 0: { /* SXTAB16 */ const uint32_t lo = (uint32_t)(base + (uint32_t)(int32_t)(int8_t)v) & 0xFFFFu;
                      const uint32_t hi = (uint32_t)((base >> 16) + (uint32_t)(int32_t)(int8_t)(v >> 16)) & 0xFFFFu; r = lo | (hi << 16); break; }
            case 4: { /* UXTAB16 */ const uint32_t lo = (base + (v & 0xFFu)) & 0xFFFFu;
                      const uint32_t hi = ((base >> 16) + ((v >> 16) & 0xFFu)) & 0xFFFFu; r = lo | (hi << 16); break; }
            case 2: r = base + (uint32_t)(int32_t)(int8_t)v; break;   /* SXTAB */
            case 3: r = base + (uint32_t)(int32_t)(int16_t)v; break;  /* SXTAH */
            case 6: r = base + (v & 0xFFu); break;                    /* UXTAB */
            default: r = base + (v & 0xFFFFu); break;                 /* UXTAH */
            }
            s->gprs[rd] = r; return;
        }
    }
    if (op1 == 0x18u && op2 == 0u) {                          /* USAD8 / USADA8 A8.8.264-265 */
        const uint32_t d = (w >> 16) & 15u, ra = (w >> 12) & 15u, m = R(s, w >> 8), n = R(s, w); uint32_t sum = 0;
        for (uint32_t i = 0; i < 4u; i++) { const int32_t x = (int32_t)((n >> (8u * i)) & 0xFFu) - (int32_t)((m >> (8u * i)) & 0xFFu); sum += (uint32_t)(x < 0 ? -x : x); }
        s->gprs[d] = (ra == 15u) ? sum : sum + R(s, ra); return;
    }
    if ((op1 & 0x18u) == 0x10u) {                             /* SDIV / UDIV A8.8.165 / A8.8.248 */
        const uint32_t d = (w >> 16) & 15u, m = R(s, w >> 8), n = R(s, w);
        if (!m) { s->gprs[d] = 0; return; }
        if ((op1 & 7u) == 1u) s->gprs[d] = (n == 0x80000000u && m == 0xFFFFFFFFu) ? n : (uint32_t)((int32_t)n / (int32_t)m);
        else s->gprs[d] = n / m;
        return;
    }
}

void __cdecl HelperThunk(ArmCpuState* s, uint32_t w) { Helper(s, w); }

}  /* namespace azera_media */

static uint8_t* PlaceArmMediaHelper(uint8_t* cursor, DecodedInsn* d, BlockContext*) {
    using namespace x86;
    EmitPush32(cursor, d->immediate);
    EmitPushReg(cursor, kStateReg);
    EmitCall(cursor, reinterpret_cast<void*>(&azera_media::HelperThunk));
    EmitAddRegImm32(cursor, kEsp, 8);
    return cursor;
}

static bool MarkArmMediaHelper(DecodedInsn* insn, uint32_t word) {
    insn->immediate = word;
    insn->place_fn  = &PlaceArmMediaHelper;
    return true;
}

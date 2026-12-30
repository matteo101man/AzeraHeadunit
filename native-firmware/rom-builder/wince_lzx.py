#!/usr/bin/env python3
"""Deterministic WinCE 6.0 ROM LZX Compressor (`CEDecompressROM` / `BINDecompress` compatible).

Produces byte-exact WinCE 6.0 ROM `FILESentry` (`FILE_ATTRIBUTE_COMPRESSED` 0x0800)
compressed streams verified against BOTH:
  1. `extract_wince_rom.py` (`wince_decompr.CEDecompressROM`)
  2. The real ARM `kernel.dll` `CEDecompressROM` (`0x8404F7EC`) from `original-os.nb0`

Format (verified against `original-os.nb0` and `kernel.dll` `0x8404F7EC` / `0x84051C64`):
  - Outer header: `num_blocks * 3` bytes, where `num_blocks = 2 if n == 0 else ((n - 1) >> 12) + 2`
      entry[0]          = 24-bit LE uncompressed file size `n`
      entry[1..B]       = 24-bit LE cumulative byte offset after each 4096-byte block
  - Each 4096-byte (or final partial) block:
      16-byte header (`<4I`):
        window_bits       = 16 (64 KiB LZX window, 32 position slots, 512 main symbols)
        block_uncomp_len  = uncompressed bytes in this block (1..4096)
        chunk_comp_len    = byte length of following LZX bitstream
        chunk_uncomp_len  = block_uncomp_len
      Followed by `chunk_comp_len` bytes of standard Microsoft LZX bitstream
      (`intel_flag = 0`, `BLOCKTYPE_VERBATIM` or `BLOCKTYPE_UNCOMPRESSED` fallback).
"""
from __future__ import annotations

import heapq
import struct

BLOCK_SIZE = 4096
WINDOW_BITS = 16
POSITION_SLOTS = 32  # LZXConstants.position_slots[16 - 15]
MAIN_ELEMENTS = 256 + (POSITION_SLOTS << 3)  # 512
LENTREE_ELEMENTS = 249
PRETREE_ELEMENTS = 20

EXTRA_BITS = [
    0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
    7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13, 14, 14,
]
POSITION_BASE = [
    0, 1, 2, 3, 4, 6, 8, 12, 16, 24, 32, 48, 64, 96, 128, 192,
    256, 384, 512, 768, 1024, 1536, 2048, 3072, 4096, 6144, 8192, 12288,
    16384, 24576, 32768, 49152,
]

# Fast lookup table for offset -> (slot, extra_bits_count, extra_bits_val) for distances 1..4095
# Note: in LZX, formatted_offset = distance + 2 (so distance 1 -> formatted 3 -> slot 3)
_DIST_SLOT = [0] * (BLOCK_SIZE + 1)
_DIST_EXTRA_BITS = [0] * (BLOCK_SIZE + 1)
_DIST_EXTRA_VAL = [0] * (BLOCK_SIZE + 1)


def _init_dist_tables() -> None:
    for d in range(1, BLOCK_SIZE + 1):
        foff = d + 2
        # Find largest slot with POSITION_BASE[slot] <= foff
        lo, hi = 3, POSITION_SLOTS - 1
        while lo < hi:
            mid = (lo + hi + 1) >> 1
            if POSITION_BASE[mid] <= foff:
                lo = mid
            else:
                hi = mid - 1
        _DIST_SLOT[d] = lo
        _DIST_EXTRA_BITS[d] = EXTRA_BITS[lo]
        _DIST_EXTRA_VAL[d] = foff - POSITION_BASE[lo]


_init_dist_tables()


class _LzxBitWriter:
    """Packs bits MSB-first into 16-bit little-endian words (matching LZX BitBuffer)."""

    __slots__ = ("_out", "_buf", "_bits")

    def __init__(self) -> None:
        self._out = bytearray()
        self._buf = 0
        self._bits = 0

    def write_bits(self, val: int, nbits: int) -> None:
        if nbits == 0:
            return
        self._buf = (self._buf << nbits) | (val & ((1 << nbits) - 1))
        self._bits += nbits
        while self._bits >= 16:
            shift = self._bits - 16
            word = (self._buf >> shift) & 0xFFFF
            self._out.append(word & 0xFF)
            self._out.append((word >> 8) & 0xFF)
            self._bits = shift
            self._buf &= (1 << shift) - 1

    def finish(self) -> bytes:
        if self._bits > 0:
            word = (self._buf << (16 - self._bits)) & 0xFFFF
            self._out.append(word & 0xFF)
            self._out.append((word >> 8) & 0xFF)
            self._buf = 0
            self._bits = 0
        return bytes(self._out)


def _build_huffman_lengths(freqs: list[int], max_bits: int) -> list[int]:
    """Build deterministic length-limited canonical Huffman code lengths (complete tree)."""
    nsyms = len(freqs)
    active = [i for i, f in enumerate(freqs) if f > 0]
    lengths = [0] * nsyms
    if not active:
        return lengths

    if len(active) == 1:
        s0 = active[0]
        s1 = (s0 + 1) % nsyms
        lengths[s0] = 1
        lengths[s1] = 1
        return lengths

    # Standard Huffman tree construction using deterministic tie-breaking on symbol index
    heap = [(freqs[s], s, s) for s in active]
    heapq.heapify(heap)
    next_id = nsyms
    children: dict[int, tuple[int, int]] = {}
    while len(heap) > 1:
        f1, _, n1 = heapq.heappop(heap)
        f2, _, n2 = heapq.heappop(heap)
        node = next_id
        next_id += 1
        children[node] = (n1, n2)
        heapq.heappush(heap, (f1 + f2, node, node))

    root = heap[0][2]
    stack = [(root, 0)]
    max_len = 0
    while stack:
        node, depth = stack.pop()
        if node < nsyms:
            lengths[node] = depth
            if depth > max_len:
                max_len = depth
        else:
            lchild, rchild = children[node]
            stack.append((lchild, depth + 1))
            stack.append((rchild, depth + 1))

    if max_len <= max_bits:
        return lengths

    # Kraft-inequality length limiting (guaranteed valid, complete tree <= max_bits)
    kraft_target = 1 << max_bits
    for s in active:
        if lengths[s] > max_bits:
            lengths[s] = max_bits

    kraft = sum(1 << (max_bits - lengths[s]) for s in active)

    # First reduce oversubscribed Kraft sum by lengthening shortest codes (highest freq last)
    if kraft > kraft_target:
        # Sort active symbols by (length asc, freq asc, sym desc)
        while kraft > kraft_target:
            # Find symbol with length < max_bits, preferring lowest frequency among largest length < max_bits
            best_s = -1
            best_key = None
            for s in active:
                ln = lengths[s]
                if ln < max_bits:
                    k = (-ln, freqs[s], -s)
                    if best_key is None or k < best_key:
                        best_key = k
                        best_s = s
            assert best_s >= 0, "Cannot satisfy Kraft bound"
            old_ln = lengths[best_s]
            lengths[best_s] = old_ln + 1
            kraft -= 1 << (max_bits - old_ln - 1)

    # If undersubscribed (kraft < kraft_target), shorten longest codes with highest frequency
    if kraft < kraft_target:
        # Sort active symbols by (freq desc, sym asc)
        by_freq = sorted(active, key=lambda s: (-freqs[s], s))
        while kraft < kraft_target:
            progressed = False
            for s in by_freq:
                ln = lengths[s]
                if ln > 1:
                    delta = 1 << (max_bits - ln)
                    if kraft + delta <= kraft_target:
                        lengths[s] = ln - 1
                        kraft += delta
                        progressed = True
                        break
            if not progressed:
                break

    assert sum(1 << (max_bits - lengths[s]) for s in active) == kraft_target
    return lengths


def _make_canonical_codes(lengths: list[int]) -> list[int]:
    """Compute canonical Huffman codewords matching LZXDecoder.__make_decode_table."""
    max_len = max(lengths) if lengths else 0
    codes = [0] * len(lengths)
    if max_len == 0:
        return codes
    bl_count = [0] * (max_len + 1)
    for ln in lengths:
        if ln > 0:
            bl_count[ln] += 1
    next_code = [0] * (max_len + 1)
    code = 0
    for bits in range(1, max_len + 1):
        code = (code + bl_count[bits - 1]) << 1
        next_code[bits] = code
    for sym, ln in enumerate(lengths):
        if ln > 0:
            codes[sym] = next_code[ln]
            next_code[ln] += 1
    return codes


def _encode_tree_lengths(bw: _LzxBitWriter, lens: list[int], first: int, last: int) -> None:
    """Encode a slice of code lengths using LZX pretree RLE + delta coding (starting from prev=0)."""
    # Build RLE token stream: (sym, extra_bits, extra_val, repeat_sym_if_19)
    tokens: list[tuple[int, int, int, int]] = []
    pre_freqs = [0] * PRETREE_ELEMENTS
    i = first
    while i < last:
        val = lens[i]
        if val == 0:
            run = 1
            while i + run < last and lens[i + run] == 0:
                run += 1
            rem = run
            while rem > 0:
                if rem >= 20:
                    take = min(rem, 51)
                    tokens.append((18, 5, take - 20, -1))
                    pre_freqs[18] += 1
                    rem -= take
                elif rem >= 4:
                    take = min(rem, 19)
                    tokens.append((17, 4, take - 4, -1))
                    pre_freqs[17] += 1
                    rem -= take
                else:
                    # Emit literal zero length (delta from prev=0 -> (0 - 0) % 17 == 0)
                    for _ in range(rem):
                        tokens.append((0, 0, 0, -1))
                        pre_freqs[0] += 1
                    rem = 0
            i += run
        else:
            run = 1
            while i + run < last and lens[i + run] == val and run < 5:
                run += 1
            delta = (17 - val) % 17  # prev is 0 at start of block: (0 + 17 - delta) % 17 == val
            if run >= 4:
                take = min(run, 5)
                tokens.append((19, 1, take - 4, delta))
                pre_freqs[19] += 1
                pre_freqs[delta] += 1
                i += take
            else:
                tokens.append((delta, 0, 0, -1))
                pre_freqs[delta] += 1
                i += 1

    pre_lens = _build_huffman_lengths(pre_freqs, max_bits=15)
    pre_codes = _make_canonical_codes(pre_lens)

    # Write 20 x 4-bit pretree lengths
    for x in range(PRETREE_ELEMENTS):
        bw.write_bits(pre_lens[x], 4)

    # Emit tokens
    for sym, ebits, eval_, rep_sym in tokens:
        bw.write_bits(pre_codes[sym], pre_lens[sym])
        if ebits:
            bw.write_bits(eval_, ebits)
        if rep_sym >= 0:
            bw.write_bits(pre_codes[rep_sym], pre_lens[rep_sym])


def _lz77_tokenize_block(data: bytes) -> list[tuple]:
    """Fast greedy LZ77 tokenizer for a <= 4096-byte LZX block.

    Returns list of tokens:
      - Literal: (0, byte_val)
      - Match:   (1, main_sym, len_footer_or_-1, extra_bits, extra_val)
    """
    n = len(data)
    tokens = []
    # Hash table mapping 2-byte/3-byte prefix to list of recent positions
    # 4096-byte block is tiny, so a 3-byte hash + 2-byte check for R0/R1/R2 is both fast & tight!
    head3: dict[int, list[int]] = {}
    r0 = r1 = r2 = 1
    pos = 0
    max_chain = 32

    while pos < n:
        best_len = 1
        best_dist = 0
        rem = n - pos
        max_m = 257 if rem > 257 else rem

        if rem >= 2:
            b0 = data[pos]
            b1 = data[pos + 1]

            # Check repeat offsets R0, R1, R2 first (often yield cheap 2-byte matches!)
            for rdist in (r0, r1, r2):
                if 0 < rdist <= pos:
                    cand = pos - rdist
                    if data[cand] == b0 and data[cand + 1] == b1:
                        mlen = 2
                        while mlen < max_m and data[cand + mlen] == data[pos + mlen]:
                            mlen += 1
                        if mlen > best_len:
                            best_len = mlen
                            best_dist = rdist
                            if best_len == max_m:
                                break

            # Check 3-byte hash chain for longer matches
            if rem >= 3 and best_len < max_m:
                h = (b0 << 16) | (b1 << 8) | data[pos + 2]
                chain = head3.get(h)
                if chain is not None:
                    checked = 0
                    for idx in range(len(chain) - 1, -1, -1):
                        cand = chain[idx]
                        # Quick reject using byte at best_len
                        if best_len >= 3 and data[cand + best_len] != data[pos + best_len]:
                            checked += 1
                            if checked >= max_chain:
                                break
                            continue
                        if data[cand] == b0 and data[cand + 1] == b1 and data[cand + 2] == data[pos + 2]:
                            mlen = 3
                            while mlen < max_m and data[cand + mlen] == data[pos + mlen]:
                                mlen += 1
                            if mlen > best_len:
                                best_len = mlen
                                best_dist = pos - cand
                                if best_len == max_m:
                                    break
                        checked += 1
                        if checked >= max_chain:
                            break
                    chain.append(pos)
                else:
                    head3[h] = [pos]

        # Only emit a 2-byte match if it's a repeat offset or very close distance (< 32)
        if best_len == 2 and best_dist not in (r0, r1, r2) and best_dist > 30:
            best_len = 1

        if best_len >= 2:
            # Update hash for skipped positions inside match (limit to 8 for speed)
            if best_len <= 16:
                end_ins = min(pos + best_len, n - 2)
                for k in range(pos + 1, end_ins):
                    hk = (data[k] << 16) | (data[k + 1] << 8) | data[k + 2]
                    c = head3.get(hk)
                    if c is not None:
                        c.append(k)
                    else:
                        head3[hk] = [k]

            # Encode match offset slot + repeat-offset LRU update
            if best_dist == r0:
                slot = 0
                ebits = 0
                eval_ = 0
            elif best_dist == r1:
                slot = 1
                ebits = 0
                eval_ = 0
                r0, r1 = r1, r0
            elif best_dist == r2:
                slot = 2
                ebits = 0
                eval_ = 0
                r0, r2 = r2, r0
            else:
                slot = _DIST_SLOT[best_dist]
                ebits = _DIST_EXTRA_BITS[best_dist]
                eval_ = _DIST_EXTRA_VAL[best_dist]
                r2 = r1
                r1 = r0
                r0 = best_dist

            len_adj = best_len - 2
            if len_adj < 7:
                len_hdr = len_adj
                len_ftr = -1
            else:
                len_hdr = 7
                len_ftr = len_adj - 7
            main_sym = 256 + (slot << 3) + len_hdr
            tokens.append((1, main_sym, len_ftr, ebits, eval_))
            pos += best_len
        else:
            tokens.append((0, data[pos]))
            pos += 1

    return tokens


def _encode_uncompressed_block(data: bytes) -> bytes:
    """Encode a block using LZX BLOCKTYPE_UNCOMPRESSED (3)."""
    n = len(data)
    bw = _LzxBitWriter()
    bw.write_bits(0, 1)  # intel_flag = 0
    bw.write_bits(3, 3)  # BLOCKTYPE_UNCOMPRESSED = 3
    bw.write_bits(n, 24)  # block_length
    hdr = bw.finish()  # 28 bits -> 4 bytes (2 16-bit LE words)
    assert len(hdr) == 4
    body = hdr + struct.pack("<3I", 1, 1, 1) + data
    if n & 1:
        body += b"\x00"
    return body


def _encode_verbatim_block(data: bytes) -> bytes:
    """Encode a <= 4096-byte block using LZX BLOCKTYPE_VERBATIM (1)."""
    n = len(data)
    tokens = _lz77_tokenize_block(data)

    main_freqs = [0] * MAIN_ELEMENTS
    len_freqs = [0] * LENTREE_ELEMENTS
    for tok in tokens:
        if tok[0] == 0:
            main_freqs[tok[1]] += 1
        else:
            main_freqs[tok[1]] += 1
            if tok[2] >= 0:
                len_freqs[tok[2]] += 1

    main_lens = _build_huffman_lengths(main_freqs, max_bits=16)
    len_lens = _build_huffman_lengths(len_freqs, max_bits=16)
    main_codes = _make_canonical_codes(main_lens)
    len_codes = _make_canonical_codes(len_lens)

    bw = _LzxBitWriter()
    bw.write_bits(0, 1)  # intel_flag = 0
    bw.write_bits(1, 3)  # BLOCKTYPE_VERBATIM = 1
    bw.write_bits(n, 24)  # block_length

    # MainTree lengths in two halves (0..256, 256..MAIN_ELEMENTS) + LengthTree (0..249)
    _encode_tree_lengths(bw, main_lens, 0, 256)
    _encode_tree_lengths(bw, main_lens, 256, MAIN_ELEMENTS)
    _encode_tree_lengths(bw, len_lens, 0, LENTREE_ELEMENTS)

    # Emit payload symbols
    for tok in tokens:
        if tok[0] == 0:
            sym = tok[1]
            bw.write_bits(main_codes[sym], main_lens[sym])
        else:
            sym, lftr, ebits, eval_ = tok[1], tok[2], tok[3], tok[4]
            bw.write_bits(main_codes[sym], main_lens[sym])
            if lftr >= 0:
                bw.write_bits(len_codes[lftr], len_lens[lftr])
            if ebits:
                bw.write_bits(eval_, ebits)

    return bw.finish()


def compress_lzx_block(data: bytes) -> bytes:
    """Compress a single <= 4096-byte block and wrap with 16-byte BINDecompress header."""
    n = len(data)
    assert 1 <= n <= BLOCK_SIZE, f"Invalid block size {n}"

    verbatim = _encode_verbatim_block(data)
    uncomp = _encode_uncompressed_block(data)
    payload = verbatim if len(verbatim) <= len(uncomp) else uncomp

    # 16-byte BINDecompress block header: (window_bits, block_uncomp_len, comp_len, chunk_uncomp_len)
    return struct.pack("<4I", WINDOW_BITS, n, len(payload), n) + payload


def compress_rom_file(data: bytes) -> bytes:
    """Compress an entire file into WinCE 6.0 ROM `CEDecompressROM` LZX format."""
    n = len(data)
    if n == 0 or n >= (1 << 24):
        raise ValueError(f"WinCE ROM LZX file size must be 1..16777215 bytes, got {n}")

    num_blocks = ((n - 1) >> 12) + 2  # entry 0 = uncomp size; entries 1..num_blocks-1 = block end offsets
    header_len = num_blocks * 3
    blocks = []
    offsets = []
    cur = header_len

    for off in range(0, n, BLOCK_SIZE):
        blk = compress_lzx_block(data[off : off + BLOCK_SIZE])
        blocks.append(blk)
        cur += len(blk)
        offsets.append(cur)

    assert len(offsets) == num_blocks - 1
    if cur >= (1 << 24):
        raise ValueError(f"Compressed stream size {cur} exceeds 24-bit offset table limit")

    out = bytearray(cur)
    out[0:3] = n.to_bytes(3, "little")
    for idx, end_off in enumerate(offsets, start=1):
        out[idx * 3 : idx * 3 + 3] = end_off.to_bytes(3, "little")

    pos = header_len
    for blk in blocks:
        out[pos : pos + len(blk)] = blk
        pos += len(blk)
    assert pos == cur
    return bytes(out)

#!/usr/bin/env python3
"""Export pretrained dog-qiuqiu/FastestDet ONNX model to compact INT8 binary
(azera-det-int8.bin) for zero-dependency C/SMLAD inference on WinCE 6.0 ARM Cortex-A8.

Binary format ('AZD1', little-endian):
  Header (64 bytes):
    char     magic[4]       = "AZD1"
    uint32_t version        = 1
    uint32_t num_ops
    uint32_t num_slots      (reusable float32 NHWC activation buffer slots)
    uint32_t obj_slot       (output slot for 1-ch objectness logits)
    uint32_t reg_slot       (output slot for 4-ch bbox regression logits)
    uint32_t cls_slot       (output slot for 80-ch COCO class logits)
    uint32_t weight_bytes   (total bytes of payload after op table + slot table)
    uint32_t ref_w, ref_h   (default recommended input size: 160 x 128)
    uint32_t reserved[6]

  Slot table (num_slots * 4 bytes):
    uint32_t max_elems[num_slots]   (exact max float elements needed at ref_w x ref_h,
                                     scaled proportionally for other stride-32 sizes;
                                     actually stored as scale_num/div: C and stride_shift)
    Wait: to support ANY stride-32 input resolution (e.g. 160x128, 192x160, 352x352),
    we store per slot: uint16_t max_c, uint8_t min_shift (spatial divisor = 1 << min_shift), uint8_t pad.

  Op table (num_ops * 48 bytes):
    uint8_t  op_type
    uint8_t  flags          (bit 0 = fuse_relu)
    uint8_t  ksize          (1, 3, or 5)
    uint8_t  stride         (1 or 2)
    uint8_t  pad            (0, 1, or 2)
    uint8_t  n_in           (1, 2, or 3)
    uint8_t  n_out          (1 or 2)
    uint8_t  reserved0
    uint16_t in_slots[3]
    uint16_t out_slots[2]
    uint16_t in_c           (for CONV/DWCONV)
    uint16_t out_c          (for CONV/DWCONV)
    uint16_t in_c_list[3]   (for CONCAT/SHUFFLE_SPLIT)
    uint32_t w_off          (byte offset into weight blob for int8 weights)
    uint32_t s_off          (byte offset into weight blob for float32 w_scale[out_c])
    uint32_t b_off          (byte offset into weight blob for float32 bias[out_c])
    uint32_t reserved1

  Weight blob (weight_bytes, 4-byte aligned segments):
    - CONV weights:   int8[out_c * k * k * in_c] in [oc, ky, kx, ic] layout (4-byte padded)
    - DWCONV weights: int8[k * k * c]            in [ky, kx, c] layout (4-byte padded)
    - Scales:         float32[out_c]
    - Biases:         float32[out_c]
"""
import argparse
import os
import struct
import sys
from pathlib import Path

import numpy as np
import onnx
from onnx import numpy_helper

OP_CONV = 1
OP_DWCONV = 2
OP_MAXPOOL3S2P1 = 3
OP_AVGPOOL3S2P1 = 4
OP_SHUFFLE_SPLIT = 5
OP_UPSAMPLE2X = 6
OP_CONCAT = 7
OP_ADD_RELU = 8

OP_NAMES = {
    OP_CONV: "CONV",
    OP_DWCONV: "DWCONV",
    OP_MAXPOOL3S2P1: "MAXPOOL3S2P1",
    OP_AVGPOOL3S2P1: "AVGPOOL3S2P1",
    OP_SHUFFLE_SPLIT: "SHUFFLE_SPLIT",
    OP_UPSAMPLE2X: "UPSAMPLE2X",
    OP_CONCAT: "CONCAT",
    OP_ADD_RELU: "ADD_RELU",
}

COCO_NAMES = [
    "person", "bicycle", "car", "motorcycle", "airplane", "bus", "train", "truck",
    "boat", "traffic light", "fire hydrant", "stop sign", "parking meter", "bench",
    "bird", "cat", "dog", "horse", "sheep", "cow", "elephant", "bear", "zebra",
    "giraffe", "backpack", "umbrella", "handbag", "tie", "suitcase", "frisbee",
    "skis", "snowboard", "sports ball", "kite", "baseball bat", "baseball glove",
    "skateboard", "surfboard", "tennis racket", "bottle", "wine glass", "cup",
    "fork", "knife", "spoon", "bowl", "banana", "apple", "sandwich", "orange",
    "broccoli", "carrot", "hot dog", "pizza", "donut", "cake", "chair", "couch",
    "potted plant", "bed", "dining table", "toilet", "tv", "laptop", "mouse",
    "remote", "keyboard", "cell phone", "microwave", "oven", "toaster", "sink",
    "refrigerator", "book", "clock", "vase", "scissors", "teddy bear", "hair drier",
    "toothbrush",
]


def get_attr(node, name, default=None):
    for a in node.attribute:
        if a.name == name:
            if a.type == onnx.AttributeProto.INT:
                return a.i
            if a.type == onnx.AttributeProto.INTS:
                return list(a.ints)
            if a.type == onnx.AttributeProto.FLOAT:
                return a.f
            if a.type == onnx.AttributeProto.STRING:
                return a.s.decode("utf-8", errors="replace")
    return default


def parse_fastestdet_graph(onnx_path: Path):
    model = onnx.load(str(onnx_path))
    g = model.graph
    inits = {i.name: numpy_helper.to_array(i) for i in g.initializer}
    nodes = list(g.node)

    # Track tensor (C, shift) where spatial dims are (H >> shift, W >> shift)
    in_name = g.input[0].name
    tinfo = {in_name: (3, 0)}

    # Build consumer map to detect safe fusion
    consumers = {}
    for idx, n in enumerate(nodes):
        for inp in n.input:
            if inp and inp not in inits:
                consumers.setdefault(inp, []).append(idx)

    ops = []
    i = 0
    obj_name = reg_name = cls_name = None

    while i < len(nodes):
        n = nodes[i]
        op = n.op_type

        if op == "Conv":
            x_name = n.input[0]
            w = inits[n.input[1]].astype(np.float32)  # [OC, IC/g, KH, KW]
            b = inits[n.input[2]].astype(np.float32) if len(n.input) > 2 else np.zeros(w.shape[0], np.float32)
            groups = get_attr(n, "group", 1)
            ks = get_attr(n, "kernel_shape", [w.shape[2], w.shape[3]])
            strides = get_attr(n, "strides", [1, 1])
            pads = get_attr(n, "pads", [0, 0, 0, 0])
            assert ks[0] == ks[1] and strides[0] == strides[1] and pads[0] == pads[1] == pads[2] == pads[3]
            out_name = n.output[0]
            fuse_relu = 0
            if i + 1 < len(nodes) and nodes[i + 1].op_type == "Relu" and nodes[i + 1].input[0] == out_name and len(consumers.get(out_name, [])) == 1:
                out_name = nodes[i + 1].output[0]
                fuse_relu = 1
                i += 1
            in_c, in_shift = tinfo[x_name]
            out_c = w.shape[0]
            out_shift = in_shift + (1 if strides[0] == 2 else 0)
            if groups == 1:
                assert w.shape[1] == in_c
                ops.append({
                    "type": OP_CONV,
                    "flags": fuse_relu,
                    "ksize": ks[0],
                    "stride": strides[0],
                    "pad": pads[0],
                    "inputs": [x_name],
                    "outputs": [out_name],
                    "in_c": in_c,
                    "out_c": out_c,
                    "w": w,
                    "b": b,
                })
            else:
                assert groups == in_c == out_c and w.shape[1] == 1
                ops.append({
                    "type": OP_DWCONV,
                    "flags": fuse_relu,
                    "ksize": ks[0],
                    "stride": strides[0],
                    "pad": pads[0],
                    "inputs": [x_name],
                    "outputs": [out_name],
                    "in_c": in_c,
                    "out_c": out_c,
                    "w": w,
                    "b": b,
                })
            tinfo[out_name] = (out_c, out_shift)
            # Detect the 3 final head outputs right before Sigmoid/Softmax/Concat
            if out_c == 1 and ks[0] == 1 and fuse_relu == 0:
                obj_name = out_name
            elif out_c == 4 and ks[0] == 1 and fuse_relu == 0:
                reg_name = out_name
            elif out_c == 80 and ks[0] == 1 and fuse_relu == 0:
                cls_name = out_name
            i += 1

        elif op == "MaxPool":
            x_name = n.input[0]
            out_name = n.output[0]
            assert get_attr(n, "kernel_shape") == [3, 3]
            assert get_attr(n, "strides") == [2, 2]
            assert get_attr(n, "pads") == [1, 1, 1, 1]
            in_c, in_shift = tinfo[x_name]
            ops.append({
                "type": OP_MAXPOOL3S2P1,
                "flags": 0,
                "ksize": 3,
                "stride": 2,
                "pad": 1,
                "inputs": [x_name],
                "outputs": [out_name],
                "in_c": in_c,
                "out_c": in_c,
            })
            tinfo[out_name] = (in_c, in_shift + 1)
            i += 1

        elif op == "Concat":
            # Check if this is the final output Concat (obj + reg + cls) -> skip
            if obj_name and reg_name and cls_name and i == len(nodes) - 1:
                i += 1
                continue
            # Check if this is a ShuffleSplit sequence:
            # Concat -> Reshape([C,2,HW]) -> Transpose([1,0,2]) -> Reshape([2,-1,C,H,W]) -> Gather(0) & Gather(1)
            if (i + 5 < len(nodes) and
                nodes[i + 1].op_type == "Reshape" and
                nodes[i + 2].op_type == "Transpose" and
                nodes[i + 3].op_type == "Reshape" and
                nodes[i + 4].op_type == "Gather" and
                nodes[i + 5].op_type == "Gather"):
                a_name, b_name = n.input[0], n.input[1]
                g0 = int(inits[nodes[i + 4].input[1]])
                g1 = int(inits[nodes[i + 5].input[1]])
                assert g0 == 0 and g1 == 1
                out0 = nodes[i + 4].output[0]
                out1 = nodes[i + 5].output[0]
                ca, sa = tinfo[a_name]
                cb, sb = tinfo[b_name]
                assert ca == cb and sa == sb and ca % 2 == 0
                ops.append({
                    "type": OP_SHUFFLE_SPLIT,
                    "flags": 0,
                    "ksize": 0,
                    "stride": 1,
                    "pad": 0,
                    "inputs": [a_name, b_name],
                    "outputs": [out0, out1],
                    "in_c": ca,
                    "out_c": ca,
                    "in_c_list": [ca, cb, 0],
                })
                tinfo[out0] = (ca, sa)
                tinfo[out1] = (ca, sa)
                i += 6
            else:
                inps = list(n.input)
                assert 2 <= len(inps) <= 3
                c_list = [tinfo[x][0] for x in inps]
                s_list = [tinfo[x][1] for x in inps]
                assert len(set(s_list)) == 1
                out_name = n.output[0]
                tot_c = sum(c_list)
                ops.append({
                    "type": OP_CONCAT,
                    "flags": 0,
                    "ksize": 0,
                    "stride": 1,
                    "pad": 0,
                    "inputs": inps,
                    "outputs": [out_name],
                    "in_c": tot_c,
                    "out_c": tot_c,
                    "in_c_list": c_list + [0] * (3 - len(c_list)),
                })
                tinfo[out_name] = (tot_c, s_list[0])
                i += 1

        elif op == "Resize":
            x_name = n.input[0]
            out_name = n.output[0]
            in_c, in_shift = tinfo[x_name]
            assert in_shift >= 1
            ops.append({
                "type": OP_UPSAMPLE2X,
                "flags": 0,
                "ksize": 2,
                "stride": 2,
                "pad": 0,
                "inputs": [x_name],
                "outputs": [out_name],
                "in_c": in_c,
                "out_c": in_c,
            })
            tinfo[out_name] = (in_c, in_shift - 1)
            i += 1

        elif op == "Pad":
            assert i + 1 < len(nodes) and nodes[i + 1].op_type == "AveragePool"
            x_name = n.input[0]
            out_name = nodes[i + 1].output[0]
            in_c, in_shift = tinfo[x_name]
            ops.append({
                "type": OP_AVGPOOL3S2P1,
                "flags": 0,
                "ksize": 3,
                "stride": 2,
                "pad": 1,
                "inputs": [x_name],
                "outputs": [out_name],
                "in_c": in_c,
                "out_c": in_c,
            })
            tinfo[out_name] = (in_c, in_shift + 1)
            i += 2

        elif op == "Add":
            assert i + 1 < len(nodes) and nodes[i + 1].op_type == "Relu"
            a_name, b_name = n.input[0], n.input[1]
            out_name = nodes[i + 1].output[0]
            ca, sa = tinfo[a_name]
            cb, sb = tinfo[b_name]
            assert ca == cb and sa == sb
            ops.append({
                "type": OP_ADD_RELU,
                "flags": 1,
                "ksize": 0,
                "stride": 1,
                "pad": 0,
                "inputs": [a_name, b_name],
                "outputs": [out_name],
                "in_c": ca,
                "out_c": ca,
            })
            tinfo[out_name] = (ca, sa)
            i += 2

        elif op in ("Sigmoid", "Transpose", "Softmax"):
            # Handled natively in C post-processing decoder on obj/reg/cls slots
            i += 1
        else:
            raise RuntimeError(f"Unsupported op {op} at index {i}")

    assert obj_name and reg_name and cls_name, "Failed to locate obj/reg/cls head outputs"
    return in_name, ops, tinfo, (obj_name, reg_name, cls_name)


def allocate_slots(in_name, ops, tinfo, out_names):
    """Greedy liveness-based slot allocator so peak activation RAM stays minimal."""
    last_use = {}
    for idx, op in enumerate(ops):
        for inp in op["inputs"]:
            last_use[inp] = idx
    for outn in out_names:
        last_use[outn] = len(ops) + 1

    name_to_slot = {}
    slot_live_until = []
    slot_max_elems_unit = []  # max of C / (4^shift) at ref scale
    slot_meta = []  # (max_c, min_shift) -> wait, store max (C * (1 << (2*(5-shift))))!

    # Simpler & exact: track exact required elements at normalized 32x32 base (1 cell at shift=5 -> 1024 cells at shift=0)
    # Wait: at any stride-32 input (W, H), spatial area at shift s is (W >> s) * (H >> s) = (W*H) >> (2*s).
    # So total floats = C * (W*H) >> (2*s) = (W*H / 1024) * (C * (1024 >> (2*s))).
    # Wait: shift=0 has 1024x cells per grid cell! So unit_elems = C * (1024 >> (2*s)) is an EXACT integer!
    def unit_elems(name):
        c, s = tinfo[name]
        return c * (1024 >> (2 * s))

    def alloc(name, cur_idx):
        ue = unit_elems(name)
        best_slot = None
        best_waste = 1 << 60
        for s_idx, until in enumerate(slot_live_until):
            if until < cur_idx:
                # Prefer reusing a slot with similar size to minimize total RAM
                waste = abs(slot_max_elems_unit[s_idx] - ue)
                if waste < best_waste:
                    best_waste = waste
                    best_slot = s_idx
        if best_slot is not None:
            slot_live_until[best_slot] = last_use.get(name, cur_idx)
            if ue > slot_max_elems_unit[best_slot]:
                slot_max_elems_unit[best_slot] = ue
            name_to_slot[name] = best_slot
            return best_slot
        s_idx = len(slot_live_until)
        slot_live_until.append(last_use.get(name, cur_idx))
        slot_max_elems_unit.append(ue)
        name_to_slot[name] = s_idx
        return s_idx

    # Slot 0 is ALWAYS input
    alloc(in_name, -1)
    assert name_to_slot[in_name] == 0

    for idx, op in enumerate(ops):
        # Important: outputs cannot alias any input of the SAME op!
        in_slots = {name_to_slot[inp] for inp in op["inputs"]}
        # Temporarily bump in_slots live_until >= idx so they aren't reused by this op's outputs
        saved = {}
        for sl in in_slots:
            saved[sl] = slot_live_until[sl]
            if slot_live_until[sl] < idx:
                slot_live_until[sl] = idx
        for outn in op["outputs"]:
            alloc(outn, idx)
        for sl, val in saved.items():
            slot_live_until[sl] = val

    return name_to_slot, slot_max_elems_unit


def quantize_per_channel(w_oc_flat: np.ndarray):
    """Symmetric per-output-channel INT8 quantization: w ≈ q * scale."""
    oc = w_oc_flat.shape[0]
    flat = w_oc_flat.reshape(oc, -1)
    max_abs = np.max(np.abs(flat), axis=1)
    scales = np.where(max_abs > 1e-8, max_abs / 127.0, 1.0 / 127.0).astype(np.float32)
    q = np.clip(np.round(flat / scales[:, None]), -127, 127).astype(np.int8)
    return q.reshape(w_oc_flat.shape), scales


def export_binary(onnx_path: Path, out_bin: Path, ref_w=160, ref_h=128):
    in_name, ops, tinfo, (obj_name, reg_name, cls_name) = parse_fastestdet_graph(onnx_path)
    name_to_slot, slot_units = allocate_slots(in_name, ops, tinfo, (obj_name, reg_name, cls_name))

    weight_blob = bytearray()

    def append_aligned(data: bytes) -> int:
        while len(weight_blob) % 4 != 0:
            weight_blob.append(0)
        off = len(weight_blob)
        weight_blob.extend(data)
        while len(weight_blob) % 4 != 0:
            weight_blob.append(0)
        return off

    op_records = bytearray()
    total_weights = 0
    for op in ops:
        t = op["type"]
        in_slots = [name_to_slot[x] for x in op["inputs"]]
        out_slots = [name_to_slot[x] for x in op["outputs"]]
        in_slots_p = in_slots + [0] * (3 - len(in_slots))
        out_slots_p = out_slots + [0] * (2 - len(out_slots))
        in_c_list = op.get("in_c_list", [0, 0, 0])

        w_off = s_off = b_off = 0
        if t == OP_CONV:
            # ONNX w is [OC, IC, KH, KW] -> transpose to [OC, KH, KW, IC]
            w_nhwc = np.ascontiguousarray(op["w"].transpose(0, 2, 3, 1))
            q, scales = quantize_per_channel(w_nhwc)
            b = np.ascontiguousarray(op["b"], dtype=np.float32)
            w_off = append_aligned(q.tobytes())
            s_off = append_aligned(scales.tobytes())
            b_off = append_aligned(b.tobytes())
            total_weights += q.size
        elif t == OP_DWCONV:
            # ONNX w is [C, 1, KH, KW] -> quantize per channel [C, KH*KW], then store [KH, KW, C]
            w_c = op["w"].reshape(op["out_c"], op["ksize"], op["ksize"])
            q_c, scales = quantize_per_channel(w_c)
            q_khwc = np.ascontiguousarray(q_c.transpose(1, 2, 0))  # [KH, KW, C]
            b = np.ascontiguousarray(op["b"], dtype=np.float32)
            w_off = append_aligned(q_khwc.tobytes())
            s_off = append_aligned(scales.tobytes())
            b_off = append_aligned(b.tobytes())
            total_weights += q_khwc.size

        rec = struct.pack(
            "<BBBBBBBBHHHHHHHHHHIIII",
            t,
            op["flags"],
            op["ksize"],
            op["stride"],
            op["pad"],
            len(in_slots),
            len(out_slots),
            0,
            in_slots_p[0], in_slots_p[1], in_slots_p[2],
            out_slots_p[0], out_slots_p[1],
            op["in_c"], op["out_c"],
            in_c_list[0], in_c_list[1], in_c_list[2],
            w_off, s_off, b_off, 0,
        )
        assert len(rec) == 44
        op_records.extend(rec)

    header = struct.pack(
        "<4sIIIIIIIIIIIIIII",
        b"AZD1",
        1,
        len(ops),
        len(slot_units),
        name_to_slot[obj_name],
        name_to_slot[reg_name],
        name_to_slot[cls_name],
        len(weight_blob),
        ref_w,
        ref_h,
        0, 0, 0, 0, 0, 0,
    )
    assert len(header) == 64
    slot_table = struct.pack(f"<{len(slot_units)}I", *slot_units)

    out_bin.parent.mkdir(parents=True, exist_ok=True)
    with out_bin.open("wb") as f:
        f.write(header)
        f.write(slot_table)
        f.write(op_records)
        f.write(weight_blob)

    arena_floats_ref = sum(u * (ref_w * ref_h // 1024) for u in slot_units)
    print(f"Exported {out_bin} ({out_bin.stat().st_size:,} bytes)")
    print(f"  Ops: {len(ops)}, Reusable slots: {len(slot_units)}, INT8 weights: {total_weights:,}")
    print(f"  Activation arena @ {ref_w}x{ref_h}: {arena_floats_ref * 4 / 1024:.1f} KiB ({arena_floats_ref:,} floats)")
    return in_name, ops, tinfo, (obj_name, reg_name, cls_name)


# ---------------------------------------------------------------------------
# Reference FP32 & Simulated INT8 Runners (NumPy) for end-to-end verification
# ---------------------------------------------------------------------------
def conv_nhwc_np(x, w_nhwc, b, stride, pad, relu, quant_sim=False):
    # x: [H, W, IC], w_nhwc: [OC, KH, KW, IC]
    H, W, IC = x.shape
    OC, KH, KW, _ = w_nhwc.shape
    if pad > 0:
        xp = np.pad(x, ((pad, pad), (pad, pad), (0, 0)), mode="constant")
    else:
        xp = x
    OH = (H + 2 * pad - KH) // stride + 1
    OW = (W + 2 * pad - KW) // stride + 1

    if KH == 1 and KW == 1 and stride == 1:
        col = xp.reshape(OH * OW, IC)
        w2 = w_nhwc.reshape(OC, IC)
    else:
        # im2col
        cols = []
        for ky in range(KH):
            for kx in range(KW):
                cols.append(xp[ky:ky + OH * stride:stride, kx:kx + OW * stride:stride, :])
        col = np.concatenate(cols, axis=2).reshape(OH * OW, KH * KW * IC)
        w2 = w_nhwc.reshape(OC, KH * KW * IC)

    if quant_sim:
        q_w, s_w = quantize_per_channel(w2)
        amax = float(np.max(np.abs(col)))
        s_a = amax / 127.0 if amax > 1e-8 else 1.0 / 127.0
        q_a = np.clip(np.round(col / s_a), -127, 127).astype(np.int32)
        acc = q_a @ q_w.astype(np.int32).T
        y = acc.astype(np.float32) * (s_a * s_w[None, :]) + b[None, :]
    else:
        y = col @ w2.T + b[None, :]

    if relu:
        y = np.maximum(y, 0.0)
    return y.reshape(OH, OW, OC).astype(np.float32)


def dwconv_nhwc_np(x, w_c_kh_kw, b, stride, pad, relu, quant_sim=False):
    H, W, C = x.shape
    _, KH, KW = w_c_kh_kw.shape
    if quant_sim:
        q_w, s_w = quantize_per_channel(w_c_kh_kw)
        w_eff = q_w.astype(np.float32) * s_w[:, None, None]
    else:
        w_eff = w_c_kh_kw
    xp = np.pad(x, ((pad, pad), (pad, pad), (0, 0)), mode="constant") if pad > 0 else x
    OH = (H + 2 * pad - KH) // stride + 1
    OW = (W + 2 * pad - KW) // stride + 1
    y = np.broadcast_to(b[None, None, :], (OH, OW, C)).copy()
    for ky in range(KH):
        for kx in range(KW):
            y += xp[ky:ky + OH * stride:stride, kx:kx + OW * stride:stride, :] * w_eff[:, ky, kx][None, None, :]
    if relu:
        y = np.maximum(y, 0.0)
    return y.astype(np.float32)


def run_graph_np(img_bgr_f32, in_name, ops, out_names, quant_sim=False):
    tensors = {in_name: img_bgr_f32}
    for op in ops:
        t = op["type"]
        if t == OP_CONV:
            w_nhwc = op["w"].transpose(0, 2, 3, 1)
            y = conv_nhwc_np(tensors[op["inputs"][0]], w_nhwc, op["b"], op["stride"], op["pad"], op["flags"] & 1, quant_sim)
            tensors[op["outputs"][0]] = y
        elif t == OP_DWCONV:
            w_c = op["w"].reshape(op["out_c"], op["ksize"], op["ksize"])
            y = dwconv_nhwc_np(tensors[op["inputs"][0]], w_c, op["b"], op["stride"], op["pad"], op["flags"] & 1, quant_sim)
            tensors[op["outputs"][0]] = y
        elif t == OP_MAXPOOL3S2P1:
            x = tensors[op["inputs"][0]]
            H, W, C = x.shape
            xp = np.pad(x, ((1, 1), (1, 1), (0, 0)), mode="constant", constant_values=-1e30)
            OH, OW = H // 2, W // 2
            y = np.full((OH, OW, C), -1e30, np.float32)
            for ky in range(3):
                for kx in range(3):
                    y = np.maximum(y, xp[ky:ky + OH * 2:2, kx:kx + OW * 2:2, :])
            tensors[op["outputs"][0]] = y
        elif t == OP_AVGPOOL3S2P1:
            x = tensors[op["inputs"][0]]
            H, W, C = x.shape
            xp = np.pad(x, ((1, 1), (1, 1), (0, 0)), mode="constant", constant_values=0.0)
            OH, OW = H // 2, W // 2
            y = np.zeros((OH, OW, C), np.float32)
            for ky in range(3):
                for kx in range(3):
                    y += xp[ky:ky + OH * 2:2, kx:kx + OW * 2:2, :]
            tensors[op["outputs"][0]] = y / 9.0
        elif t == OP_SHUFFLE_SPLIT:
            a = tensors[op["inputs"][0]]
            b = tensors[op["inputs"][1]]
            cat = np.concatenate([a, b], axis=2)  # [H, W, 2C]
            tensors[op["outputs"][0]] = np.ascontiguousarray(cat[:, :, 0::2])
            tensors[op["outputs"][1]] = np.ascontiguousarray(cat[:, :, 1::2])
        elif t == OP_UPSAMPLE2X:
            x = tensors[op["inputs"][0]]
            tensors[op["outputs"][0]] = np.repeat(np.repeat(x, 2, axis=0), 2, axis=1)
        elif t == OP_CONCAT:
            tensors[op["outputs"][0]] = np.concatenate([tensors[n] for n in op["inputs"]], axis=2)
        elif t == OP_ADD_RELU:
            y = tensors[op["inputs"][0]] + tensors[op["inputs"][1]]
            tensors[op["outputs"][0]] = np.maximum(y, 0.0)
    return tensors[out_names[0]], tensors[out_names[1]], tensors[out_names[2]]


def decode_dets(obj_l, reg_l, cls_l, img_w, img_h, thresh=0.45, iou_thresh=0.45):
    gh, gw, _ = obj_l.shape
    obj = 1.0 / (1.0 + np.exp(-np.clip(obj_l[..., 0], -40, 40)))
    # softmax over 80 classes
    cmax = np.max(cls_l, axis=2, keepdims=True)
    cexp = np.exp(np.clip(cls_l - cmax, -40, 0))
    cprob = cexp / np.sum(cexp, axis=2, keepdims=True)
    best_cls = np.argmax(cprob, axis=2)
    best_cp = np.max(cprob, axis=2)
    score = (obj ** 0.6) * (best_cp ** 0.4)

    preds = []
    for h in range(gh):
        for w in range(gw):
            sc = float(score[h, w])
            if sc > thresh:
                r = reg_l[h, w]
                dx = float(np.tanh(r[0]))
                dy = float(np.tanh(r[1]))
                bw = float(1.0 / (1.0 + np.exp(-np.clip(r[2], -40, 40))))
                bh = float(1.0 / (1.0 + np.exp(-np.clip(r[3], -40, 40))))
                cx = (w + dx) / gw
                cy = (h + dy) / gh
                x1 = max(0, min(img_w - 1, int((cx - 0.5 * bw) * img_w)))
                y1 = max(0, min(img_h - 1, int((cy - 0.5 * bh) * img_h)))
                x2 = max(0, min(img_w - 1, int((cx + 0.5 * bw) * img_w)))
                y2 = max(0, min(img_h - 1, int((cy + 0.5 * bh) * img_h)))
                preds.append([x1, y1, x2, y2, sc, int(best_cls[h, w])])

    if not preds:
        return []
    preds.sort(key=lambda p: p[4], reverse=True)
    keep = []
    while preds:
        cur = preds.pop(0)
        keep.append(cur)
        nxt = []
        a1 = (cur[2] - cur[0] + 1) * (cur[3] - cur[1] + 1)
        for p in preds:
            xx1 = max(cur[0], p[0])
            yy1 = max(cur[1], p[1])
            xx2 = min(cur[2], p[2])
            yy2 = min(cur[3], p[3])
            inter = max(0, xx2 - xx1 + 1) * max(0, yy2 - yy1 + 1)
            a2 = (p[2] - p[0] + 1) * (p[3] - p[1] + 1)
            iou = inter / float(a1 + a2 - inter + 1e-6)
            if iou <= iou_thresh:
                nxt.append(p)
        preds = nxt
    return keep


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--onnx", default=r"D:\AzeraHeadunit\analysis\vision-models\fastestdet\FastestDet.onnx")
    ap.add_argument("--out", default=r"D:\AzeraHeadunit\usb-sky-menu\source-replacement\vision\azera-det-int8.bin")
    ap.add_argument("--test-img", action="append", default=[])
    ap.add_argument("--size", default="160x128")
    ap.add_argument("--thresh", type=float, default=0.45)
    args = ap.parse_args()

    rw, rh = [int(v) for v in args.size.lower().split("x")]
    in_name, ops, tinfo, out_names = export_binary(Path(args.onnx), Path(args.out), rw, rh)

    if args.test_img:
        from PIL import Image
        for img_path in args.test_img:
            im = Image.open(img_path).convert("RGB")
            W, H = im.size
            im_r = im.resize((rw, rh), Image.BILINEAR)
            arr_rgb = np.asarray(im_r, dtype=np.float32) / 255.0
            arr_bgr = arr_rgb[:, :, ::-1].copy()
            print(f"\n=== Test image: {img_path} ({W}x{H}) @ {rw}x{rh} ===")
            for mode, qsim in [("FP32", False), ("INT8-sim", True)]:
                o, r, c = run_graph_np(arr_bgr, in_name, ops, out_names, quant_sim=qsim)
                dets = decode_dets(o, r, c, W, H, thresh=args.thresh)
                print(f"  [{mode}] {len(dets)} detections:")
                for x1, y1, x2, y2, sc, ci in dets:
                    print(f"    {COCO_NAMES[ci]:14s} score={sc:.3f} box=({x1},{y1})-({x2},{y2})")


if __name__ == "__main__":
    main()

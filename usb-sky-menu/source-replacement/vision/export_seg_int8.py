#!/usr/bin/env python3
"""Export pretrained YOLOv8n-seg to compact pure static-INT8 binary ('AZD2')
(azera-seg-int8.bin) for zero-dependency C / ARMv7 SMLAD inference on WinCE 6.0
OMAP3530 Cortex-A8 (NO NEON, NO VFPLite float in conv loops).

Key optimizations for OMAP3530 Cortex-A8:
  1. Fuses all BatchNorm layers into Conv2d weights & biases.
  2. Swaps layer-0 stem RGB->BGR input channels at export time so runtime feeds
     raw BGR directly (zero channel-swap overhead, 100% compatible with AZD1).
  3. Prunes the 80-class COCO classification head down to ONLY the 6 road
     classes [0:person, 1:bicycle, 2:car, 3:motorcycle, 5:bus, 7:truck].
  4. Schedules cv4 (mask coeffs) + proto (32-ch stride-4 prototypes) AFTER
     detection heads (Phase 2) so empty frames skip 28% of MACs lazily!
  5. Pure static asymmetric INT8 activations + per-channel symmetric INT8
     weights + ARMv7 SMMULR integer requantization + 256-byte SiLU LUTs
     (zero expf() and zero float32 in the entire forward pass!).
"""
import argparse
import os
import struct
import sys
from pathlib import Path

import numpy as np
import torch
import torch.nn as nn
from PIL import Image

# AZD2 Op Codes
OP_CONV = 1
OP_CONVT2X2 = 2
OP_MAXPOOL5S1P2 = 3
OP_UPSAMPLE2X = 4
OP_SPLIT = 5
OP_CONCAT = 6
OP_ADD = 7

OP_NAMES = {
    OP_CONV: "CONV",
    OP_CONVT2X2: "CONVT2X2",
    OP_MAXPOOL5S1P2: "MAXPOOL5S1P2",
    OP_UPSAMPLE2X: "UPSAMPLE2X",
    OP_SPLIT: "SPLIT",
    OP_CONCAT: "CONCAT",
    OP_ADD: "ADD",
}

# 6 road classes pruned from 80 COCO classes
ROAD_COCO_IDS = [0, 1, 2, 3, 5, 7]
ROAD_NAMES = ["person", "bicycle", "car", "motorcycle", "bus", "truck"]
ROAD_CLS_MAP = [1, 2, 2, 2, 2, 2]  # 1=PERSON, 2=VEHICLE


def silu_np(x: np.ndarray) -> np.ndarray:
    x64 = np.clip(x.astype(np.float64), -60.0, 60.0)
    return (x64 / (1.0 + np.exp(-x64))).astype(np.float32)


def extract_yolov8_seg_graph(pt_path: str):
    """Load YOLOv8n-seg, fuse BN, swap stem RGB->BGR, prune 80->6 road classes,
    and lower into an explicit flat list of AZD2 ops (Phase 1 det + Phase 2 seg)."""
    from ultralytics import YOLO

    yolo = YOLO(pt_path)
    m = yolo.model.eval().cpu().fuse()

    ops = []
    tinfo = {"input": (3, 0)}  # name -> (channels, spatial_shift)
    tid_counter = [0]

    def new_name(prefix: str) -> str:
        tid_counter[0] += 1
        return f"{prefix}_{tid_counter[0]}"

    def add_conv(x_name: str, conv_mod: nn.Conv2d, has_silu: bool, tag: str, swap_bgr: bool = False):
        w = conv_mod.weight.detach().cpu().numpy().astype(np.float32)  # [OC, IC, KH, KW]
        if swap_bgr:
            w = w[:, [2, 1, 0], :, :].copy()
        if conv_mod.bias is not None:
            b = conv_mod.bias.detach().cpu().numpy().astype(np.float32)
        else:
            b = np.zeros(w.shape[0], dtype=np.float32)
        ks = conv_mod.kernel_size[0]
        st = conv_mod.stride[0]
        pd = conv_mod.padding[0]
        assert conv_mod.groups == 1
        assert ks == conv_mod.kernel_size[1] and st == conv_mod.stride[1] and pd == conv_mod.padding[1]
        in_c, in_s = tinfo[x_name]
        oc = w.shape[0]
        assert w.shape[1] == in_c
        out_s = in_s + (1 if st == 2 else 0)
        out_name = new_name(tag)
        ops.append({
            "type": OP_CONV,
            "has_silu": has_silu,
            "ksize": ks,
            "stride": st,
            "pad": pd,
            "inputs": [x_name],
            "outputs": [out_name],
            "in_c": in_c,
            "out_c": oc,
            "w": w,
            "b": b,
            "tag": tag,
        })
        tinfo[out_name] = (oc, out_s)
        return out_name

    def add_conv_block(x_name: str, blk, tag: str, swap_bgr: bool = False):
        has_silu = not isinstance(blk.act, nn.Identity)
        return add_conv(x_name, blk.conv, has_silu, tag, swap_bgr=swap_bgr)

    def add_c2f(x_name: str, c2f, tag: str):
        y_cv1 = add_conv_block(x_name, c2f.cv1, f"{tag}_cv1")
        c2 = tinfo[y_cv1][0]
        sh = tinfo[y_cv1][1]
        assert c2 % 2 == 0
        ch = c2 // 2
        y0 = new_name(f"{tag}_s0")
        y1 = new_name(f"{tag}_s1")
        ops.append({
            "type": OP_SPLIT,
            "has_silu": False,
            "ksize": 0, "stride": 1, "pad": 0,
            "inputs": [y_cv1],
            "outputs": [y0, y1],
            "in_c": c2, "out_c": ch,
            "in_c_list": [ch, ch, 0, 0],
            "tag": f"{tag}_split",
        })
        tinfo[y0] = (ch, sh)
        tinfo[y1] = (ch, sh)
        parts = [y0, y1]
        for bi, bn in enumerate(c2f.m):
            prev = parts[-1]
            h1 = add_conv_block(prev, bn.cv1, f"{tag}_b{bi}_c1")
            h2 = add_conv_block(h1, bn.cv2, f"{tag}_b{bi}_c2")
            if bn.add:
                h_add = new_name(f"{tag}_b{bi}_add")
                ops.append({
                    "type": OP_ADD,
                    "has_silu": False,
                    "ksize": 0, "stride": 1, "pad": 0,
                    "inputs": [prev, h2],
                    "outputs": [h_add],
                    "in_c": ch, "out_c": ch,
                    "tag": f"{tag}_b{bi}_add",
                })
                tinfo[h_add] = (ch, sh)
                parts.append(h_add)
            else:
                parts.append(h2)
        assert len(parts) <= 4
        cat_name = new_name(f"{tag}_cat")
        c_list = [tinfo[p][0] for p in parts]
        tot_c = sum(c_list)
        ops.append({
            "type": OP_CONCAT,
            "has_silu": False,
            "ksize": 0, "stride": 1, "pad": 0,
            "inputs": parts,
            "outputs": [cat_name],
            "in_c": tot_c, "out_c": tot_c,
            "in_c_list": c_list + [0] * (4 - len(c_list)),
            "tag": f"{tag}_cat",
        })
        tinfo[cat_name] = (tot_c, sh)
        return add_conv_block(cat_name, c2f.cv2, f"{tag}_cv2")

    def add_sppf(x_name: str, sppf, tag: str):
        x0 = add_conv_block(x_name, sppf.cv1, f"{tag}_cv1")
        ch, sh = tinfo[x0]
        parts = [x0]
        for pi in range(3):
            yp = new_name(f"{tag}_mp{pi}")
            ops.append({
                "type": OP_MAXPOOL5S1P2,
                "has_silu": False,
                "ksize": 5, "stride": 1, "pad": 2,
                "inputs": [parts[-1]],
                "outputs": [yp],
                "in_c": ch, "out_c": ch,
                "tag": f"{tag}_mp{pi}",
            })
            tinfo[yp] = (ch, sh)
            parts.append(yp)
        cat_name = new_name(f"{tag}_cat")
        ops.append({
            "type": OP_CONCAT,
            "has_silu": False,
            "ksize": 0, "stride": 1, "pad": 0,
            "inputs": parts,
            "outputs": [cat_name],
            "in_c": ch * 4, "out_c": ch * 4,
            "in_c_list": [ch, ch, ch, ch],
            "tag": f"{tag}_cat",
        })
        tinfo[cat_name] = (ch * 4, sh)
        return add_conv_block(cat_name, sppf.cv2, f"{tag}_cv2")

    # Walk backbone + neck layers 0..21
    layer_out = {}
    x = "input"
    for idx in range(22):
        mod = m.model[idx]
        f_idx = mod.f
        cname = type(mod).__name__
        if cname == "Conv":
            inp = x if f_idx == -1 else layer_out[f_idx]
            x = add_conv_block(inp, mod, f"m{idx}", swap_bgr=(idx == 0))
        elif cname == "C2f":
            inp = x if f_idx == -1 else layer_out[f_idx]
            x = add_c2f(inp, mod, f"m{idx}")
        elif cname == "SPPF":
            inp = x if f_idx == -1 else layer_out[f_idx]
            x = add_sppf(inp, mod, f"m{idx}")
        elif cname == "Upsample":
            inp = x if f_idx == -1 else layer_out[f_idx]
            ch, sh = tinfo[inp]
            out_n = new_name(f"m{idx}_up")
            ops.append({
                "type": OP_UPSAMPLE2X,
                "has_silu": False,
                "ksize": 2, "stride": 2, "pad": 0,
                "inputs": [inp],
                "outputs": [out_n],
                "in_c": ch, "out_c": ch,
                "tag": f"m{idx}_up",
            })
            tinfo[out_n] = (ch, sh - 1)
            x = out_n
        elif cname == "Concat":
            inps = [x if fi == -1 else layer_out[fi] for fi in f_idx]
            c_list = [tinfo[n][0] for n in inps]
            s_list = [tinfo[n][1] for n in inps]
            assert len(set(s_list)) == 1
            out_n = new_name(f"m{idx}_cat")
            ops.append({
                "type": OP_CONCAT,
                "has_silu": False,
                "ksize": 0, "stride": 1, "pad": 0,
                "inputs": inps,
                "outputs": [out_n],
                "in_c": sum(c_list), "out_c": sum(c_list),
                "in_c_list": c_list + [0] * (4 - len(c_list)),
                "tag": f"m{idx}_cat",
            })
            tinfo[out_n] = (sum(c_list), s_list[0])
            x = out_n
        else:
            raise RuntimeError(f"Unexpected module {idx}: {cname}")
        layer_out[idx] = x

    seg = m.model[22]
    p_feats = [layer_out[fi] for fi in seg.f]  # [P3 (15), P4 (18), P5 (21)]

    # Phase 1: Detection heads (box DFL + pruned 6-class cls)
    box_names = []
    cls_names = []
    for s in range(3):
        pf = p_feats[s]
        # cv2[s]: box DFL (64 ch)
        b0 = add_conv_block(pf, seg.cv2[s][0], f"box_s{s}_0")
        b1 = add_conv_block(b0, seg.cv2[s][1], f"box_s{s}_1")
        b2 = add_conv(b1, seg.cv2[s][2], False, f"box_s{s}_2")
        box_names.append(b2)

        # cv3[s]: cls pruned to 6 road classes!
        c0 = add_conv_block(pf, seg.cv3[s][0], f"cls_s{s}_0")
        c1 = add_conv_block(c0, seg.cv3[s][1], f"cls_s{s}_1")
        c2_orig = seg.cv3[s][2]
        # Prune output channels from 80 -> 6 road classes
        w_pruned = c2_orig.weight.detach().cpu().numpy()[ROAD_COCO_IDS].astype(np.float32)
        b_pruned = c2_orig.bias.detach().cpu().numpy()[ROAD_COCO_IDS].astype(np.float32)
        c2_name = new_name(f"cls_s{s}_2")
        in_c, in_s = tinfo[c1]
        ops.append({
            "type": OP_CONV,
            "has_silu": False,
            "ksize": 1, "stride": 1, "pad": 0,
            "inputs": [c1],
            "outputs": [c2_name],
            "in_c": in_c,
            "out_c": len(ROAD_COCO_IDS),
            "w": w_pruned,
            "b": b_pruned,
            "tag": f"cls_s{s}_2",
        })
        tinfo[c2_name] = (len(ROAD_COCO_IDS), in_s)
        cls_names.append(c2_name)

    det_num_ops = len(ops)

    # Phase 2: Segmentation heads (LAZILY skipped when zero road detections!)
    mc_names = []
    for s in range(3):
        pf = p_feats[s]
        mc0 = add_conv_block(pf, seg.cv4[s][0], f"mc_s{s}_0")
        mc1 = add_conv_block(mc0, seg.cv4[s][1], f"mc_s{s}_1")
        mc2 = add_conv(mc1, seg.cv4[s][2], False, f"mc_s{s}_2")
        mc_names.append(mc2)

    # Proto head from P3 (p_feats[0])
    pr = seg.proto
    pr1 = add_conv_block(p_feats[0], pr.cv1, "proto_cv1")
    # ConvTranspose2d(64, 64, k=2, s=2) -> weight shape in PyTorch is [IC, OC, KH, KW]
    ct = pr.upsample
    w_ct = ct.weight.detach().cpu().numpy().astype(np.float32)  # [IC, OC, 2, 2]
    b_ct = ct.bias.detach().cpu().numpy().astype(np.float32) if ct.bias is not None else np.zeros(w_ct.shape[1], np.float32)
    in_c, in_s = tinfo[pr1]
    oc = w_ct.shape[1]
    pr_up = new_name("proto_up")
    ops.append({
        "type": OP_CONVT2X2,
        "has_silu": False,
        "ksize": 2, "stride": 2, "pad": 0,
        "inputs": [pr1],
        "outputs": [pr_up],
        "in_c": in_c,
        "out_c": oc,
        "w": w_ct,  # [IC, OC, 2, 2]
        "b": b_ct,
        "tag": "proto_up",
    })
    tinfo[pr_up] = (oc, in_s - 1)
    pr2 = add_conv_block(pr_up, pr.cv2, "proto_cv2")
    proto_name = add_conv_block(pr2, pr.cv3, "proto_cv3")

    head_names = {
        "box": box_names,
        "cls": cls_names,
        "mc": mc_names,
        "proto": proto_name,
    }
    return m, ops, det_num_ops, tinfo, head_names


# ---------------------------------------------------------------------------
# Fast FP32 Graph Runner (PyTorch-backed for fast calibration & verification)
# ---------------------------------------------------------------------------
def run_graph_fp32_torch(img_bgr_f32: np.ndarray, ops, device="cuda"):
    """Run extracted graph in FP32 on GPU/CPU and record all tensor + pre-SiLU activations."""
    # img_bgr_f32: [B, H, W, 3] or [H, W, 3]
    if img_bgr_f32.ndim == 3:
        img_bgr_f32 = img_bgr_f32[None]
    x0 = torch.from_numpy(img_bgr_f32.transpose(0, 3, 1, 2)).to(device)  # NCHW
    tensors = {"input": x0}
    pre_silu = {}
    with torch.no_grad():
        for op in ops:
            t = op["type"]
            if t == OP_CONV:
                x = tensors[op["inputs"][0]]
                w = torch.from_numpy(op["w"]).to(device)
                b = torch.from_numpy(op["b"]).to(device)
                y = torch.nn.functional.conv2d(x, w, b, stride=op["stride"], padding=op["pad"])
                if op["has_silu"]:
                    pre_silu[op["outputs"][0]] = y
                    y = torch.nn.functional.silu(y)
                tensors[op["outputs"][0]] = y
            elif t == OP_CONVT2X2:
                x = tensors[op["inputs"][0]]
                w = torch.from_numpy(op["w"]).to(device)
                b = torch.from_numpy(op["b"]).to(device)
                y = torch.nn.functional.conv_transpose2d(x, w, b, stride=2, padding=0)
                tensors[op["outputs"][0]] = y
            elif t == OP_MAXPOOL5S1P2:
                x = tensors[op["inputs"][0]]
                tensors[op["outputs"][0]] = torch.nn.functional.max_pool2d(x, 5, stride=1, padding=2)
            elif t == OP_UPSAMPLE2X:
                x = tensors[op["inputs"][0]]
                tensors[op["outputs"][0]] = torch.nn.functional.interpolate(x, scale_factor=2, mode="nearest")
            elif t == OP_SPLIT:
                x = tensors[op["inputs"][0]]
                y0, y1 = x.chunk(2, dim=1)
                tensors[op["outputs"][0]] = y0
                tensors[op["outputs"][1]] = y1
            elif t == OP_CONCAT:
                tensors[op["outputs"][0]] = torch.cat([tensors[n] for n in op["inputs"]], dim=1)
            elif t == OP_ADD:
                tensors[op["outputs"][0]] = tensors[op["inputs"][0]] + tensors[op["inputs"][1]]
    return tensors, pre_silu


# ---------------------------------------------------------------------------
# Static Asymmetric INT8 Calibration & Exact SMMULR Fixed-Point Quantization
# ---------------------------------------------------------------------------
def compute_asym_qparams(vmin: float, vmax: float):
    """Compute asymmetric signed INT8 (scale, zp) mapping [vmin, vmax] -> [-128, 127]."""
    vmin = min(float(vmin), 0.0)
    vmax = max(float(vmax), 0.0)
    if vmax - vmin < 1e-6:
        return 1.0 / 127.0, 0
    scale = (vmax - vmin) / 255.0
    zp = int(round(-128.0 - vmin / scale))
    zp = max(-128, min(127, zp))
    return float(scale), int(zp)


def encode_smmulr_mult(real_mult: float):
    """Represent real_mult > 0 as (q_mult, m_shift) such that:
       real_mult ≈ (q_mult / 2^32) * 2^(-m_shift)
       with q_mult in [2^30, 2^31 - 1] (signed int32 positive).
    """
    assert real_mult > 0.0
    # Find m_shift so real_mult * 2^(m_shift + 32) in [2^30, 2^31)
    # => real_mult * 2^m_shift in [0.25, 0.5)
    m_shift = 0
    v = real_mult
    while v < 0.25:
        v *= 2.0
        m_shift += 1
    while v >= 0.5:
        v *= 0.5
        m_shift -= 1
    q_mult = int(round(v * (1 << 32)))
    if q_mult >= (1 << 31):
        q_mult >>= 1
        m_shift -= 1
    q_mult = max(1 << 30, min((1 << 31) - 1, q_mult))
    return int(q_mult), int(m_shift)


def smmulr_i32(a: np.ndarray, b: np.ndarray) -> np.ndarray:
    """Bit-exact match for ARMv7 SMMULR rd, rn, rm:
       ((int64)a * (int64)b + 0x80000000) >> 32
    """
    prod = a.astype(np.int64) * b.astype(np.int64) + 0x80000000
    return (prod >> 32).astype(np.int32)


def requant_i32_exact(acc: np.ndarray, q_mult: np.ndarray, m_shift: np.ndarray, zp: int) -> np.ndarray:
    """Bit-exact match for C det_requant(acc, mult, shift, zp)."""
    v = smmulr_i32(acc, q_mult)
    pos = m_shift > 0
    neg = m_shift < 0
    if np.any(pos):
        sh = np.where(pos, m_shift, 1).astype(np.int32)
        rnd = np.left_shift(1, sh - 1)
        v_pos = np.right_shift(v + rnd, sh)
        v = np.where(pos, v_pos, v)
    if np.any(neg):
        sh = np.where(neg, -m_shift, 0).astype(np.int32)
        v_neg = np.left_shift(v, sh)
        v = np.where(neg, v_neg, v)
    v = np.clip(v + int(zp), -128, 127)
    return v.astype(np.int8)


def calibrate_graph(ops, head_names, calib_imgs_bgr: np.ndarray, device="cuda"):
    """Collect activation distributions across calib_imgs_bgr [N, H, W, 3] in [0, 1]
    and compute optimal static INT8 (scale, zp) for every tensor and pre-SiLU buffer."""
    head_set = set(head_names["box"] + head_names["cls"] + head_names["mc"] + [head_names["proto"]])
    cls_set = set(head_names["cls"])
    box_set = set(head_names["box"])

    # Track percentile stats by subsampling up to 200k values per tensor across batches
    stats_out = {}
    stats_pre = {}
    batch_sz = 16
    rng = np.random.default_rng(42)

    for start in range(0, len(calib_imgs_bgr), batch_sz):
        batch = calib_imgs_bgr[start:start + batch_sz]
        tensors, pre_silu = run_graph_fp32_torch(batch, ops, device=device)
        for name, t in tensors.items():
            if name == "input":
                continue
            arr = t.detach().cpu().numpy().ravel()
            if arr.size > 4096:
                idx = rng.choice(arr.size, 4096, replace=False)
                sample = arr[idx]
            else:
                sample = arr
            lo, hi = float(arr.min()), float(arr.max())
            if name not in stats_out:
                stats_out[name] = [lo, hi, [sample]]
            else:
                stats_out[name][0] = min(stats_out[name][0], lo)
                stats_out[name][1] = max(stats_out[name][1], hi)
                stats_out[name][2].append(sample)
        for name, t in pre_silu.items():
            arr = t.detach().cpu().numpy().ravel()
            if arr.size > 4096:
                idx = rng.choice(arr.size, 4096, replace=False)
                sample = arr[idx]
            else:
                sample = arr
            lo, hi = float(arr.min()), float(arr.max())
            if name not in stats_pre:
                stats_pre[name] = [lo, hi, [sample]]
            else:
                stats_pre[name][0] = min(stats_pre[name][0], lo)
                stats_pre[name][1] = max(stats_pre[name][1], hi)
                stats_pre[name][2].append(sample)

    # Exact input quantization: b in [0..255] -> q = b - 128 in [-128..127], scale=1/255, zp=-128
    tquant = {"input": (1.0 / 255.0, -128)}
    pre_quant = {}

    # Preserve exact (scale, zp) across lossless ops (Split, Upsample, MaxPool)
    op_by_out = {}
    for op in ops:
        for o in op["outputs"]:
            op_by_out[o] = op

    for op in ops:
        t = op["type"]
        if t in (OP_UPSAMPLE2X, OP_MAXPOOL5S1P2):
            tquant[op["outputs"][0]] = tquant[op["inputs"][0]]
        elif t == OP_SPLIT:
            q0 = tquant[op["inputs"][0]]
            tquant[op["outputs"][0]] = q0
            tquant[op["outputs"][1]] = q0
        elif t == OP_CONCAT:
            # If all inputs share identical (scale, zp), keep it lossless!
            in_qs = [tquant[n] for n in op["inputs"]]
            if len(set(in_qs)) == 1:
                tquant[op["outputs"][0]] = in_qs[0]
            else:
                o = op["outputs"][0]
                lo, hi, samples = stats_out[o]
                all_s = np.concatenate(samples)
                p_lo = float(np.percentile(all_s, 0.02))
                p_hi = float(np.percentile(all_s, 99.98))
                tquant[o] = compute_asym_qparams(p_lo, p_hi)
        else:
            o = op["outputs"][0]
            lo, hi, samples = stats_out[o]
            all_s = np.concatenate(samples)
            if o in cls_set:
                # Classification logits before sigmoid: anything < -5.5 has sigmoid < 0.004 (background).
                # Clamping negative tail gives ~3x finer INT8 precision in the [-5.5, +max] decision zone!
                tquant[o] = compute_asym_qparams(max(lo, -5.5), max(hi, 3.0))
            elif o in box_set:
                # DFL logits before softmax: clip extreme negative tail for sharper sub-pixel boxes
                p_lo = float(np.percentile(all_s, 0.2))
                tquant[o] = compute_asym_qparams(p_lo, hi)
            elif o in head_set:
                # Mask coeffs & protos: preserve full peaks
                tquant[o] = compute_asym_qparams(lo, hi)
            else:
                p_lo = float(np.percentile(all_s, 0.03))
                p_hi = float(np.percentile(all_s, 99.97))
                tquant[o] = compute_asym_qparams(p_lo, p_hi)

            if op["has_silu"]:
                plo, phi, psamp = stats_pre[o]
                all_p = np.concatenate(psamp)
                # Pre-SiLU negative values below -6.0 all saturate to ~0 after SiLU!
                # Clipping negative tail at -6.0 preserves 2x better precision around [-4, +max]!
                p_lo = max(-6.5, float(np.percentile(all_p, 0.05)))
                p_hi = float(np.percentile(all_p, 99.97))
                pre_quant[o] = compute_asym_qparams(p_lo, p_hi)

    return tquant, pre_quant


def quantize_ops(ops, tquant, pre_quant):
    """Quantize all weights, biases, SMMULR multipliers/shifts, SiLU LUTs, Concat LUTs, and Add params."""
    qops = []
    for op in ops:
        t = op["type"]
        qop = dict(op)
        if t == OP_CONV:
            in_s, in_zp = tquant[op["inputs"][0]]
            out_s, out_zp = tquant[op["outputs"][0]]
            if op["has_silu"]:
                dst_s, dst_zp = pre_quant[op["outputs"][0]]
                # Build 256-byte SiLU LUT: pre_q (int8) -> out_q (int8)
                q_vals = np.arange(256, dtype=np.uint8).view(np.int8).astype(np.float64)
                pre_real = dst_s * (q_vals - dst_zp)
                post_real = pre_real / (1.0 + np.exp(-np.clip(pre_real, -60.0, 60.0)))
                out_q = np.clip(np.round(post_real / out_s + out_zp), -128, 127).astype(np.int8)
                qop["lut"] = out_q.view(np.uint8)
            else:
                dst_s, dst_zp = out_s, out_zp
                qop["lut"] = None

            # w: [OC, IC, KH, KW] -> NHWC [OC, KH, KW, IC]
            w_nhwc = np.ascontiguousarray(op["w"].transpose(0, 2, 3, 1))
            oc, kh, kw, ic = w_nhwc.shape
            kdim = kh * kw * ic
            kdim_pad = (kdim + 3) & ~3
            flat = w_nhwc.reshape(oc, kdim)
            b = op["b"].astype(np.float64)

            max_abs = np.max(np.abs(flat), axis=1).astype(np.float64)
            # Floor s_w so bias_i32 never overflows int32 even for dead filters
            min_sw_bias = np.abs(b) / (in_s * 1.0e7)
            s_w = np.maximum(np.maximum(max_abs / 127.0, min_sw_bias), 1e-6)
            q_w = np.clip(np.round(flat / s_w[:, None]), -127, 127).astype(np.int8)

            # Pad each OC row to multiple of 4 bytes (only affects stem 27->28!)
            if kdim_pad > kdim:
                q_w_pad = np.zeros((oc, kdim_pad), dtype=np.int8)
                q_w_pad[:, :kdim] = q_w
            else:
                q_w_pad = np.ascontiguousarray(q_w)

            w_sum = np.sum(q_w.astype(np.int64), axis=1)
            bias_i32 = np.round(b / (in_s * s_w) - in_zp * w_sum).astype(np.int32)

            q_mult = np.zeros(oc, dtype=np.int32)
            m_shift = np.zeros(oc, dtype=np.int8)
            for c in range(oc):
                rm = float((in_s * s_w[c]) / dst_s)
                qm, ms = encode_smmulr_mult(rm)
                q_mult[c] = qm
                m_shift[c] = ms

            qop["in_zp"] = int(in_zp)
            qop["dst_zp"] = int(dst_zp)
            qop["q_w"] = q_w_pad
            qop["bias_i32"] = bias_i32
            qop["q_mult"] = q_mult
            qop["m_shift"] = m_shift

        elif t == OP_CONVT2X2:
            in_s, in_zp = tquant[op["inputs"][0]]
            out_s, out_zp = tquant[op["outputs"][0]]
            # PyTorch ConvTranspose2d weight: [IC, OC, 2, 2] -> [4 (ky*2+kx), OC, IC]
            w_pt = op["w"]  # [IC, OC, 2, 2]
            ic, oc, kh, kw = w_pt.shape
            assert kh == 2 and kw == 2 and (ic % 4 == 0)
            w_sub = np.ascontiguousarray(w_pt.transpose(2, 3, 1, 0).reshape(4, oc, ic))
            b = op["b"].astype(np.float64)

            # Quantize per (sub-pos, oc) OR per oc across all 4 sub-positions!
            # Quantizing per (sub-pos, oc) gives 4x finer weight scales for 4*64=256 entries!
            q_w_sub = np.zeros((4, oc, ic), dtype=np.int8)
            bias_sub = np.zeros((4, oc), dtype=np.int32)
            mult_sub = np.zeros((4, oc), dtype=np.int32)
            shift_sub = np.zeros((4, oc), dtype=np.int8)
            for sp in range(4):
                mat = w_sub[sp]  # [OC, IC]
                max_abs = np.max(np.abs(mat), axis=1).astype(np.float64)
                min_sw_bias = np.abs(b) / (in_s * 1.0e7)
                s_w = np.maximum(np.maximum(max_abs / 127.0, min_sw_bias), 1e-6)
                qw = np.clip(np.round(mat / s_w[:, None]), -127, 127).astype(np.int8)
                w_sum = np.sum(qw.astype(np.int64), axis=1)
                q_w_sub[sp] = qw
                bias_sub[sp] = np.round(b / (in_s * s_w) - in_zp * w_sum).astype(np.int32)
                for c in range(oc):
                    qm, ms = encode_smmulr_mult(float((in_s * s_w[c]) / out_s))
                    mult_sub[sp, c] = qm
                    shift_sub[sp, c] = ms

            qop["in_zp"] = int(in_zp)
            qop["dst_zp"] = int(out_zp)
            qop["q_w"] = np.ascontiguousarray(q_w_sub)        # [4, OC, IC]
            qop["bias_i32"] = np.ascontiguousarray(bias_sub)  # [4, OC]
            qop["q_mult"] = np.ascontiguousarray(mult_sub)    # [4, OC]
            qop["m_shift"] = np.ascontiguousarray(shift_sub)  # [4, OC]
            qop["lut"] = None

        elif t == OP_CONCAT:
            out_s, out_zp = tquant[op["outputs"][0]]
            in_qs = [tquant[n] for n in op["inputs"]]
            need_lut = any(q != (out_s, out_zp) for q in in_qs)
            qop["need_concat_lut"] = need_lut
            qop["in_zp"] = 0
            qop["dst_zp"] = int(out_zp)
            if need_lut:
                luts = []
                q_vals = np.arange(256, dtype=np.uint8).view(np.int8).astype(np.float64)
                for is_, izp in in_qs:
                    real_v = is_ * (q_vals - izp)
                    oq = np.clip(np.round(real_v / out_s + out_zp), -128, 127).astype(np.int8)
                    luts.append(oq.view(np.uint8))
                qop["lut"] = np.ascontiguousarray(np.concatenate(luts))
            else:
                qop["lut"] = None

        elif t == OP_ADD:
            sa, zpa = tquant[op["inputs"][0]]
            sb, zpb = tquant[op["inputs"][1]]
            so, zpo = tquant[op["outputs"][0]]
            ma = int(round((sa / so) * 16384.0))
            mb = int(round((sb / so) * 16384.0))
            cbias = int(round(-ma * zpa - mb * zpb)) + (zpo << 14) + 8192
            qop["add_params"] = np.array([ma, mb, cbias], dtype=np.int32)
            qop["in_zp"] = 0
            qop["dst_zp"] = int(zpo)
            qop["lut"] = None
        else:
            qop["in_zp"] = 0
            qop["dst_zp"] = 0
            qop["lut"] = None

        qops.append(qop)
    return qops


# ---------------------------------------------------------------------------
# Bit-Exact Static-INT8 Reference Runner (matches C AZD2 engine 100%!)
# ---------------------------------------------------------------------------
def run_graph_int8_exact(img_bgr_u8: np.ndarray, qops):
    """Exact bit-for-bit NumPy replica of the C AZD2 static-INT8 engine."""
    x0 = (img_bgr_u8.astype(np.int16) - 128).astype(np.int8)  # [H, W, 3]
    tensors = {"input": x0}

    for op in qops:
        t = op["type"]
        if t == OP_CONV:
            x = tensors[op["inputs"][0]]  # [H, W, IC] int8
            H, W, IC = x.shape
            OC = op["out_c"]
            ks, st, pd = op["ksize"], op["stride"], op["pad"]
            in_zp = op["in_zp"]
            if pd > 0:
                xp = np.pad(x, ((pd, pd), (pd, pd), (0, 0)), mode="constant", constant_values=in_zp)
            else:
                xp = x
            OH = (H + 2 * pd - ks) // st + 1
            OW = (W + 2 * pd - ks) // st + 1
            if ks == 1 and st == 1 and pd == 0:
                col = xp.reshape(OH * OW, IC).astype(np.int32)
                w2 = op["q_w"][:, :IC].astype(np.int32)
            else:
                cols = []
                for ky in range(ks):
                    for kx in range(ks):
                        cols.append(xp[ky:ky + OH * st:st, kx:kx + OW * st:st, :])
                col = np.concatenate(cols, axis=2).reshape(OH * OW, ks * ks * IC).astype(np.int32)
                w2 = op["q_w"][:, :ks * ks * IC].astype(np.int32)
            acc = col @ w2.T + op["bias_i32"][None, :]
            y = requant_i32_exact(acc, op["q_mult"][None, :], op["m_shift"][None, :], op["dst_zp"])
            if op["lut"] is not None:
                y = op["lut"][y.view(np.uint8)].view(np.int8)
            tensors[op["outputs"][0]] = y.reshape(OH, OW, OC)

        elif t == OP_CONVT2X2:
            x = tensors[op["inputs"][0]]  # [H, W, IC] int8
            H, W, IC = x.shape
            OC = op["out_c"]
            out = np.empty((H * 2, W * 2, OC), dtype=np.int8)
            x2d = x.reshape(H * W, IC).astype(np.int32)
            for ky in range(2):
                for kx in range(2):
                    sp = ky * 2 + kx
                    w2 = op["q_w"][sp].astype(np.int32)
                    acc = x2d @ w2.T + op["bias_i32"][sp][None, :]
                    y = requant_i32_exact(acc, op["q_mult"][sp][None, :], op["m_shift"][sp][None, :], op["dst_zp"])
                    out[ky::2, kx::2, :] = y.reshape(H, W, OC)
            tensors[op["outputs"][0]] = out

        elif t == OP_MAXPOOL5S1P2:
            x = tensors[op["inputs"][0]]
            H, W, C = x.shape
            xp = np.pad(x, ((2, 2), (2, 2), (0, 0)), mode="constant", constant_values=-128)
            y = np.full((H, W, C), -128, dtype=np.int8)
            for ky in range(5):
                for kx in range(5):
                    y = np.maximum(y, xp[ky:ky + H, kx:kx + W, :])
            tensors[op["outputs"][0]] = y

        elif t == OP_UPSAMPLE2X:
            x = tensors[op["inputs"][0]]
            tensors[op["outputs"][0]] = np.repeat(np.repeat(x, 2, axis=0), 2, axis=1)

        elif t == OP_SPLIT:
            x = tensors[op["inputs"][0]]
            ch = op["out_c"]
            tensors[op["outputs"][0]] = np.ascontiguousarray(x[:, :, :ch])
            tensors[op["outputs"][1]] = np.ascontiguousarray(x[:, :, ch:])

        elif t == OP_CONCAT:
            inps = [tensors[n] for n in op["inputs"]]
            if op["need_concat_lut"]:
                conv = []
                for idx, a in enumerate(inps):
                    lut = op["lut"][idx * 256:(idx + 1) * 256]
                    conv.append(lut[a.view(np.uint8)].view(np.int8))
                tensors[op["outputs"][0]] = np.concatenate(conv, axis=2)
            else:
                tensors[op["outputs"][0]] = np.concatenate(inps, axis=2)

        elif t == OP_ADD:
            a = tensors[op["inputs"][0]].astype(np.int32)
            b = tensors[op["inputs"][1]].astype(np.int32)
            ma, mb, cbias = [int(v) for v in op["add_params"]]
            v = (a * ma + b * mb + cbias) >> 14
            tensors[op["outputs"][0]] = np.clip(v, -128, 127).astype(np.int8)

    return tensors


# ---------------------------------------------------------------------------
# Slot Allocation & AZD2 Binary Serialization
# ---------------------------------------------------------------------------
def allocate_slots_azd2(ops, det_num_ops, tinfo, head_names):
    """Liveness-based INT8 slot allocator.
    Keeps all head outputs (box[0..2], cls[0..2], mc[0..2], proto) AND the P3/P4/P5
    feature inputs needed by Phase 2 live until end of their respective phase."""
    last_use = {}
    for idx, op in enumerate(ops):
        for inp in op["inputs"]:
            last_use[inp] = idx
    for n in head_names["box"] + head_names["cls"] + head_names["mc"] + [head_names["proto"]]:
        last_use[n] = len(ops) + 1

    name_to_slot = {}
    slot_live_until = []
    slot_max_units = []

    def unit_elems(name):
        c, s = tinfo[name]
        return c * (1024 >> (2 * s))

    def alloc(name, cur_idx):
        ue = unit_elems(name)
        best_slot = None
        best_waste = 1 << 60
        for s_idx, until in enumerate(slot_live_until):
            if until < cur_idx:
                waste = abs(slot_max_units[s_idx] - ue)
                if waste < best_waste:
                    best_waste = waste
                    best_slot = s_idx
        if best_slot is not None:
            slot_live_until[best_slot] = last_use.get(name, cur_idx)
            if ue > slot_max_units[best_slot]:
                slot_max_units[best_slot] = ue
            name_to_slot[name] = best_slot
            return best_slot
        s_idx = len(slot_live_until)
        slot_live_until.append(last_use.get(name, cur_idx))
        slot_max_units.append(ue)
        name_to_slot[name] = s_idx
        return s_idx

    alloc("input", -1)
    assert name_to_slot["input"] == 0

    for idx, op in enumerate(ops):
        in_slots = {name_to_slot[inp] for inp in op["inputs"]}
        saved = {}
        for sl in in_slots:
            saved[sl] = slot_live_until[sl]
            if slot_live_until[sl] < idx:
                slot_live_until[sl] = idx
        for outn in op["outputs"]:
            alloc(outn, idx)
        for sl, val in saved.items():
            slot_live_until[sl] = val

    assert len(slot_max_units) <= 32, f"Too many slots: {len(slot_max_units)}"
    return name_to_slot, slot_max_units


def write_azd2_binary(out_bin: Path, qops, det_num_ops, tinfo, tquant, head_names, ref_w=160, ref_h=128):
    name_to_slot, slot_units = allocate_slots_azd2(qops, det_num_ops, tinfo, head_names)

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
    total_macs_det = 0
    total_macs_seg = 0

    for idx, op in enumerate(qops):
        t = op["type"]
        in_slots = [name_to_slot[x] for x in op["inputs"]]
        out_slots = [name_to_slot[x] for x in op["outputs"]]
        in_slots_p = in_slots + [0] * (4 - len(in_slots))
        out_slots_p = out_slots + [0] * (2 - len(out_slots))
        in_c_list = op.get("in_c_list", [0, 0, 0, 0])

        flags = 0
        w_off = b_off = m_off = sh_off = lut_off = 0

        if t == OP_CONV:
            if op["lut"] is not None:
                flags |= 1
                lut_off = append_aligned(op["lut"].tobytes())
            w_off = append_aligned(op["q_w"].tobytes())
            b_off = append_aligned(op["bias_i32"].tobytes())
            m_off = append_aligned(op["q_mult"].tobytes())
            sh_off = append_aligned(op["m_shift"].tobytes())
            total_weights += op["q_w"].size

            _, out_sh = tinfo[op["outputs"][0]]
            oh = ref_h >> out_sh
            ow = ref_w >> out_sh
            mc = op["out_c"] * op["in_c"] * op["ksize"] * op["ksize"] * oh * ow
            if idx < det_num_ops:
                total_macs_det += mc
            else:
                total_macs_seg += mc

        elif t == OP_CONVT2X2:
            w_off = append_aligned(op["q_w"].tobytes())
            b_off = append_aligned(op["bias_i32"].tobytes())
            m_off = append_aligned(op["q_mult"].tobytes())
            sh_off = append_aligned(op["m_shift"].tobytes())
            total_weights += op["q_w"].size
            _, in_sh = tinfo[op["inputs"][0]]
            ih = ref_h >> in_sh
            iw = ref_w >> in_sh
            total_macs_seg += op["in_c"] * op["out_c"] * 4 * ih * iw

        elif t == OP_CONCAT:
            if op["need_concat_lut"]:
                flags |= 2
                lut_off = append_aligned(op["lut"].tobytes())

        elif t == OP_ADD:
            b_off = append_aligned(op["add_params"].tobytes())

        rec = struct.pack(
            "<BBBBBBBbbBBBHHHHHHHHHHHHIIIII",
            t, flags, op["ksize"], op["stride"], op["pad"],
            len(in_slots), len(out_slots),
            int(op["in_zp"]), int(op["dst_zp"]),
            0, 0, 0,
            in_slots_p[0], in_slots_p[1], in_slots_p[2], in_slots_p[3],
            out_slots_p[0], out_slots_p[1],
            op["in_c"], op["out_c"],
            in_c_list[0], in_c_list[1], in_c_list[2], in_c_list[3],
            w_off, b_off, m_off, sh_off, lut_off,
        )
        assert len(rec) == 56, f"Bad rec len: {len(rec)}"
        op_records.extend(rec)

    # Head quantization table: 10 entries (box[0..2], cls[0..2], mc[0..2], proto)
    head_order = head_names["box"] + head_names["cls"] + head_names["mc"] + [head_names["proto"]]
    head_qtable = bytearray()
    for hn in head_order:
        sc, zp = tquant[hn]
        head_qtable.extend(struct.pack("<fi", float(sc), int(zp)))
    assert len(head_qtable) == 80

    header = struct.pack(
        "<4sIIIIIIIIIIIIIIIIIIIIIII",
        b"AZD2",
        2,
        len(qops),
        det_num_ops,
        len(slot_units),
        len(ROAD_COCO_IDS),
        32,
        16,
        name_to_slot[head_names["box"][0]],
        name_to_slot[head_names["box"][1]],
        name_to_slot[head_names["box"][2]],
        name_to_slot[head_names["cls"][0]],
        name_to_slot[head_names["cls"][1]],
        name_to_slot[head_names["cls"][2]],
        name_to_slot[head_names["mc"][0]],
        name_to_slot[head_names["mc"][1]],
        name_to_slot[head_names["mc"][2]],
        name_to_slot[head_names["proto"]],
        ref_w,
        ref_h,
        len(weight_blob),
        0x01,  # bit 0 = person; bits 1..5 = vehicle
        0x01,  # bit 0 = input BGR with zp=-128
        0,
    )
    assert len(header) == 96
    slot_table = struct.pack(f"<{len(slot_units)}I", *slot_units)

    out_bin.parent.mkdir(parents=True, exist_ok=True)
    with out_bin.open("wb") as f:
        f.write(header)
        f.write(slot_table)
        f.write(head_qtable)
        f.write(op_records)
        f.write(weight_blob)

    arena_bytes_ref = sum(u * (ref_w * ref_h // 1024) for u in slot_units)
    print(f"Exported {out_bin} ({out_bin.stat().st_size:,} bytes = {out_bin.stat().st_size/1024/1024:.2f} MiB)")
    print(f"  Ops: {len(qops)} total ({det_num_ops} det + {len(qops)-det_num_ops} lazy seg), Slots: {len(slot_units)}")
    print(f"  INT8 weights: {total_weights:,} bytes")
    print(f"  INT8 arena @ {ref_w}x{ref_h}: {arena_bytes_ref/1024:.1f} KiB ({arena_bytes_ref:,} bytes)")
    print(f"  MACs @ {ref_w}x{ref_h}: {total_macs_det/1e6:.2f}M (det-only) + {total_macs_seg/1e6:.2f}M (lazy seg) = {(total_macs_det+total_macs_seg)/1e6:.2f}M total")
    return name_to_slot, slot_units


# ---------------------------------------------------------------------------
# YOLOv8-seg Decoder (FP32 / INT8) for Verification
# ---------------------------------------------------------------------------
def decode_yolov8_seg(tensors, head_names, tquant, in_w, in_h, is_int8=True, conf_thr=0.35, iou_thr=0.50):
    cands = []
    for s in range(3):
        stride = 8 << s
        bn = head_names["box"][s]
        cn = head_names["cls"][s]
        mn = head_names["mc"][s]
        if is_int8:
            bs, bzp = tquant[bn]
            cs, czp = tquant[cn]
            box_f = (tensors[bn].astype(np.float32) - bzp) * bs
            cls_f = (tensors[cn].astype(np.float32) - czp) * cs
            mc_raw = tensors[mn]
        else:
            box_f = tensors[bn][0].detach().cpu().numpy().transpose(1, 2, 0)
            cls_f = tensors[cn][0].detach().cpu().numpy().transpose(1, 2, 0)
            mc_raw = tensors[mn][0].detach().cpu().numpy().transpose(1, 2, 0)

        gh, gw, _ = cls_f.shape
        probs = 1.0 / (1.0 + np.exp(-np.clip(cls_f, -40.0, 40.0)))
        for gy in range(gh):
            for gx in range(gw):
                best_c = int(np.argmax(probs[gy, gx]))
                sc = float(probs[gy, gx, best_c])
                if sc < conf_thr:
                    continue
                # DFL 16-bin decode
                d = []
                for side in range(4):
                    lg = box_f[gy, gx, side * 16:(side + 1) * 16]
                    e = np.exp(lg - np.max(lg))
                    e /= np.sum(e)
                    d.append(float(np.sum(e * np.arange(16, dtype=np.float32))))
                x0 = max(0, min(999, int(round(((gx + 0.5 - d[0]) * stride) * 1000.0 / in_w))))
                y0 = max(0, min(999, int(round(((gy + 0.5 - d[1]) * stride) * 1000.0 / in_h))))
                x1 = max(x0 + 1, min(1000, int(round(((gx + 0.5 + d[2]) * stride) * 1000.0 / in_w))))
                y1 = max(y0 + 1, min(1000, int(round(((gy + 0.5 + d[3]) * stride) * 1000.0 / in_h))))
                cands.append((sc, ROAD_CLS_MAP[best_c], best_c, x0, y0, x1, y1, s, gy, gx, mc_raw[gy, gx]))

    cands.sort(key=lambda x: -x[0])
    kept = []
    for c in cands:
        sup = False
        a1 = (c[5] - c[3] + 1) * (c[6] - c[4] + 1)
        for k in kept:
            if c[1] != k[1]:
                continue
            xx0 = max(c[3], k[3]); yy0 = max(c[4], k[4])
            xx1 = min(c[5], k[5]); yy1 = min(c[6], k[6])
            if xx1 > xx0 and yy1 > yy0:
                inter = (xx1 - xx0 + 1) * (yy1 - yy0 + 1)
                a2 = (k[5] - k[3] + 1) * (k[6] - k[4] + 1)
                if inter > iou_thr * (a1 + a2 - inter):
                    sup = True
                    break
        if not sup:
            kept.append(c)
        if len(kept) >= 8:
            break

    # Decode binary masks inside each kept box on proto grid
    pn = head_names["proto"]
    if is_int8:
        ps, pzp = tquant[pn]
        proto_q = tensors[pn].astype(np.int32) - pzp
    else:
        proto_f = tensors[pn][0].detach().cpu().numpy().transpose(1, 2, 0)

    results = []
    for c in kept:
        sc, rcls, best_c, x0, y0, x1, y1, s, gy, gx, mc_vec = c
        if is_int8:
            _, mzp = tquant[head_names["mc"][s]]
            PH, PW, _ = proto_q.shape
            mc_i = mc_vec.astype(np.int32) - mzp
            px0 = max(0, (x0 * PW) // 1000)
            py0 = max(0, (y0 * PH) // 1000)
            px1 = min(PW, (x1 * PW + 999) // 1000)
            py1 = min(PH, (y1 * PH + 999) // 1000)
            mask = np.zeros((PH, PW), dtype=bool)
            if px1 > px0 and py1 > py0:
                dots = proto_q[py0:py1, px0:px1, :] @ mc_i
                mask[py0:py1, px0:px1] = dots > 0
        else:
            PH, PW, _ = proto_f.shape
            px0 = max(0, (x0 * PW) // 1000)
            py0 = max(0, (y0 * PH) // 1000)
            px1 = min(PW, (x1 * PW + 999) // 1000)
            py1 = min(PH, (y1 * PH + 999) // 1000)
            mask = np.zeros((PH, PW), dtype=bool)
            if px1 > px0 and py1 > py0:
                dots = proto_f[py0:py1, px0:px1, :] @ mc_vec
                mask[py0:py1, px0:px1] = dots > 0
        results.append({
            "score": sc, "cls": rcls, "name": ROAD_NAMES[best_c],
            "box": (x0, y0, x1, y1), "mask": mask, "mask_px": int(mask.sum()),
        })
    return results


def load_rgb565_as_rgb(path: Path, w=175, h=119) -> Image.Image:
    data = path.read_bytes()
    arr = np.frombuffer(data, dtype="<u2").reshape(h, w)
    r = ((arr >> 11) & 31) * 255 // 31
    g = ((arr >> 5) & 63) * 255 // 63
    b = (arr & 31) * 255 // 31
    return Image.fromarray(np.stack([r, g, b], axis=-1).astype(np.uint8))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--pt", default=r"C:\Users\Matteo\.gemini\antigravity\brain\6efff230-cd50-4341-a7f6-68d53bb9679e\scratch\yolov8n-seg.pt")
    ap.add_argument("--calib-dir", default=r"C:\Users\Matteo\.gemini\antigravity\brain\6efff230-cd50-4341-a7f6-68d53bb9679e\scratch\coco128-seg\images\train2017")
    ap.add_argument("--out", default=r"D:\AzeraHeadunit\usb-sky-menu\source-replacement\vision\azera-seg-int8.bin")
    ap.add_argument("--size", default="160x128")
    ap.add_argument("--verify", action="store_true")
    args = ap.parse_args()

    rw, rh = [int(v) for v in args.size.lower().split("x")]
    device = "cuda" if torch.cuda.is_available() else "cpu"
    print(f"Extracting YOLOv8n-seg graph (target {rw}x{rh}, device={device})...")
    pt_model, ops, det_num_ops, tinfo, head_names = extract_yolov8_seg_graph(args.pt)

    # 1. Verify exact FP32 parity against native PyTorch YOLOv8n-seg
    test_im = Image.open(r"D:\AzeraHeadunit\analysis\vision-models\fastestdet\test_imgs\yolo_bus.jpg").convert("RGB").resize((rw, rh), Image.BILINEAR)
    arr_rgb = np.asarray(test_im, dtype=np.float32) / 255.0
    arr_bgr = arr_rgb[:, :, ::-1].copy()
    with torch.no_grad():
        pt_out = pt_model(torch.from_numpy(arr_rgb.transpose(2, 0, 1))[None])
        pt_proto = pt_out[0][1]  # [1, 32, rh/4, rw/4]
        pt_preds = pt_out[1]     # dict with boxes, scores, feats, mask_coefficient
    g_tensors, _ = run_graph_fp32_torch(arr_bgr, ops, device="cpu")
    proto_diff = float(torch.max(torch.abs(g_tensors[head_names["proto"]] - pt_proto)))
    print(f"FP32 graph vs PyTorch proto max abs diff: {proto_diff:.2e}")
    assert proto_diff < 1e-4, f"Graph extraction mismatch: {proto_diff}"

    # 2. Gather calibration images (coco128-seg + test_imgs + real Azera camera frames)
    calib_list = []
    cdir = Path(args.calib_dir)
    if cdir.exists():
        for p in sorted(cdir.glob("*.jpg")):
            im = Image.open(p).convert("RGB").resize((rw, rh), Image.BILINEAR)
            calib_list.append(np.asarray(im, dtype=np.float32)[:, :, ::-1] / 255.0)
    for extra in [
        r"D:\AzeraHeadunit\analysis\vision-models\fastestdet\test_imgs\yolo_bus.jpg",
        r"D:\AzeraHeadunit\analysis\vision-models\fastestdet\test_imgs\yolo_zidane.jpg",
        r"D:\AzeraHeadunit\analysis\vision-models\fastestdet\test_imgs\darknet_dog.jpg",
        r"D:\AzeraHeadunit\analysis\vision-models\fastestdet\test_imgs\fastestdet_3.jpg",
    ]:
        if os.path.exists(extra):
            im = Image.open(extra).convert("RGB").resize((rw, rh), Image.BILINEAR)
            calib_list.append(np.asarray(im, dtype=np.float32)[:, :, ::-1] / 255.0)
    for r565 in [
        r"D:\AzeraHeadunit\analysis\car-logs\2026-12-01-v2043\cam-sample-v39.rgb565",
        r"D:\AzeraHeadunit\analysis\car-logs\2026-11-30-v2038\cam-sample.rgb565",
    ]:
        if os.path.exists(r565):
            im = load_rgb565_as_rgb(Path(r565)).resize((rw, rh), Image.BILINEAR)
            # Include real car frames 4x so calibration adapts well to camera gain/noise
            bgr = np.asarray(im, dtype=np.float32)[:, :, ::-1] / 255.0
            for _ in range(4):
                calib_list.append(bgr)

    calib_arr = np.stack(calib_list, axis=0)
    print(f"Calibrating static INT8 on {len(calib_arr)} images @ {rw}x{rh}...")
    tquant, pre_quant = calibrate_graph(ops, head_names, calib_arr, device=device)
    qops = quantize_ops(ops, tquant, pre_quant)

    write_azd2_binary(Path(args.out), qops, det_num_ops, tinfo, tquant, head_names, ref_w=rw, ref_h=rh)

    if args.verify:
        test_set = [
            ("yolo_bus", Image.open(r"D:\AzeraHeadunit\analysis\vision-models\fastestdet\test_imgs\yolo_bus.jpg").convert("RGB")),
            ("yolo_zidane", Image.open(r"D:\AzeraHeadunit\analysis\vision-models\fastestdet\test_imgs\yolo_zidane.jpg").convert("RGB")),
            ("darknet_dog", Image.open(r"D:\AzeraHeadunit\analysis\vision-models\fastestdet\test_imgs\darknet_dog.jpg").convert("RGB")),
            ("fastestdet_3", Image.open(r"D:\AzeraHeadunit\analysis\vision-models\fastestdet\test_imgs\fastestdet_3.jpg").convert("RGB")),
            ("azera_night_v39", load_rgb565_as_rgb(Path(r"D:\AzeraHeadunit\analysis\car-logs\2026-12-01-v2043\cam-sample-v39.rgb565"))),
        ]
        # Also pick 3 car/street images from coco128-seg
        for cid in ["000000000064.jpg", "000000000074.jpg", "000000000143.jpg", "000000000247.jpg", "000000000338.jpg"]:
            p = cdir / cid
            if p.exists():
                test_set.append((f"coco_{cid[:-4]}", Image.open(p).convert("RGB")))

        print(f"\n=== FP32 vs Pure Static-INT8 AZD2 Verification @ {rw}x{rh} ===")
        for name, im in test_set:
            im_r = im.resize((rw, rh), Image.BILINEAR)
            bgr_u8 = np.ascontiguousarray(np.asarray(im_r, dtype=np.uint8)[:, :, ::-1])
            bgr_f32 = bgr_u8.astype(np.float32) / 255.0

            ft, _ = run_graph_fp32_torch(bgr_f32, ops, device="cpu")
            qt = run_graph_int8_exact(bgr_u8, qops)

            fd = decode_yolov8_seg(ft, head_names, tquant, rw, rh, is_int8=False, conf_thr=0.28)
            qd = decode_yolov8_seg(qt, head_names, tquant, rw, rh, is_int8=True, conf_thr=0.28)

            # Compute mask IoU between best-matching FP32 and INT8 detections
            ious = []
            for d in fd:
                best_iou = 0.0
                for q in qd:
                    if q["cls"] != d["cls"]:
                        continue
                    inter = int(np.logical_and(d["mask"], q["mask"]).sum())
                    union = int(np.logical_or(d["mask"], q["mask"]).sum())
                    if union > 0:
                        best_iou = max(best_iou, inter / union)
                ious.append(best_iou)
            mean_iou = float(np.mean(ious)) if ious else 1.0

            print(f"\n[{name}] mask_IoU={mean_iou:.3f}")
            print("  FP32:", [(d["name"], round(d["score"], 2), d["box"], f"m={d['mask_px']}px") for d in fd[:5]])
            print("  INT8:", [(d["name"], round(d["score"], 2), d["box"], f"m={d['mask_px']}px") for d in qd[:5]])


if __name__ == "__main__":
    main()

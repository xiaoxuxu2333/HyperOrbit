# -*- coding: utf-8 -*-
"""1:1 MAE：原版 raw（RGB24, 无头） vs 我方 PPM(P6) 或 PPM 序列。

用法：
  python p_mae.py <orig_dir> <ours_dir> [--mask-hud]
按 r_index.txt 里的时间选最接近 snap 目标时刻的原版帧；
ours_dir 里 snap_N.ppm 按 snap 目标时刻名排序（用一个时序表）。
"""
import os, sys, numpy as np

TIMES = [3,16,33,44,56,68,78,88,94,106,118,126,136,146,158,174,186,198,210,222,234,246,256,268]

def read_ppm(path):
    with open(path, 'rb') as f:
        data = f.read()
    assert data[:2] == b'P6', path
    fields, pos = [], 2
    while len(fields) < 3:
        while data[pos:pos+1].isspace(): pos += 1
        if data[pos:pos+1] == b'#':
            while data[pos:pos+1] != b'\n': pos += 1
            continue
        s = pos
        while not data[pos:pos+1].isspace(): pos += 1
        fields.append(int(data[s:pos]))
    pos += 1
    w, h, _ = fields
    return np.frombuffer(data[pos:pos+w*h*3], dtype=np.uint8).reshape(h, w, 3).astype(np.float32)

def read_raw(path):
    data = open(path, 'rb').read()
    n = len(data)//3
    h, w = (1080, 1920) if n == 1920*1080 else (720, 1280)
    return np.frombuffer(data, dtype=np.uint8).reshape(h, w, 3).astype(np.float32)

def orig_frame_at(d, t):
    idx = os.path.join(d, 'r_index.txt')
    best, bt = None, 1e9
    with open(idx, encoding='utf-8') as f:
        for line in f:
            parts = line.split('\t')
            if len(parts) < 2: continue
            tt = float(parts[1])
            if abs(tt - t) < bt:
                bt, best = abs(tt - t), (int(parts[0]), tt)
    i, tt = best
    return os.path.join(d, 'r_%05d.raw' % i), tt

def main():
    od, md = sys.argv[1], sys.argv[2]
    print(f"{'t(s)':>6} {'orig_t':>8} {'MAE':>7} {'p95':>7} {'origMean':>9} {'ourMean':>8} {'dMean':>8}")
    res = []
    for k, t in enumerate(TIMES):
        op = os.path.join(od, 'w%03d' % k)
        p =os.path.join(op, 'r_index.txt')
        if not os.path.exists(p):
            print(f"{t:6d}  (未捕获)"); continue
        o, ot = orig_frame_at(op, t)
        mp = os.path.join(md, 'snap_%d.ppm' % k)
        if not os.path.exists(mp):
            print(f"{t:6d}  (缺我方帧)"); continue
        A, B = read_raw(o), read_ppm(mp)
        if A.shape != B.shape:
            print(f"{t:6d}  尺寸不一致 {A.shape} vs {B.shape}"); continue
        dl = np.abs(A.mean(axis=2) - B.mean(axis=2))
        mae, p95 = dl.mean(), np.percentile(dl, 95)
        res.append((t, mae))
        print(f"{t:6d} {ot:8.3f} {mae:7.2f} {p95:7.1f} {A.mean():9.2f} {B.mean():8.2f} {B.mean()-A.mean():8.2f}")
    if res:
        ms = np.array([m for _, m in res])
        print(f"\n帧数={len(res)}  MAE mean={ms.mean():.2f} median={np.median(ms):.2f} >15 帧={int((ms>15).sum())}")

main()

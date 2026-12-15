# -*- coding: utf-8 -*-
"""基线对拍：当前渲染帧 vs 冻结基线帧，逐字节量化差异。

和 p_mae.py 的分工：
  p_mae.py   = 「原版 raw vs 我方 PPM」质量评估（MAE/p95）
  base_cmp.py= 「冻结基线 PPM vs 当前 PPM」回归判定（同一 exe 口径下应为 0 差）

MAE 口径与 p_mae.py 一致：逐像素先取三通道均值，再求绝对差均值（0..255）。

两种用法：
  # 单进程多帧（snap_0..N 与 frames_csv 对齐）
  python base_cmp.py <基线谱目录> <本次run目录> "3,88,268" [--json]

  # 每帧独立目录（check.ps1 的实际用法，pairs.json = [{"t":"3","ppm":"...\\snap_0.ppm"}, ...]）
  python base_cmp.py <基线谱目录> --pairs pairs.json [--json]

<基线谱目录> = temp\\baselines\\frozen\\<Tag>\\<CHART>，内部按 t<t>\\snap_0.ppm 存帧。
输出字段：idx | t | base_mae | cur_mae | delta | max_diff | diff_bytes | mean_shift
判定逻辑在 check.ps1，这里只出数（保持工具单一职责）。
"""
import json
import os
import sys

import numpy as np


def read_ppm(path):
    with open(path, 'rb') as f:
        data = f.read()
    if data[:2] != b'P6':
        raise ValueError('not a P6 ppm: ' + path)
    fields, pos, n = [], 2, len(data)
    while len(fields) < 3:
        while pos < n and data[pos:pos + 1].isspace():
            pos += 1
        if pos < n and data[pos:pos + 1] == b'#':
            while pos < n and data[pos:pos + 1] != b'\n':
                pos += 1
            continue
        s = pos
        while pos < n and not data[pos:pos + 1].isspace():
            pos += 1
        fields.append(int(data[s:pos]))
    pos += 1
    w, h, _ = fields
    expect = w * h * 3
    body = data[pos:pos + expect]
    if len(body) != expect:
        raise ValueError('%s: 像素数据不足 %d/%d' % (path, len(body), expect))
    return np.frombuffer(body, dtype=np.uint8).reshape(h, w, 3)


def frame_row(idx, t, base_path, cur_path):
    if not os.path.exists(base_path):
        return dict(idx=idx, t=float(t), missing_base=base_path)
    if not os.path.exists(cur_path):
        return dict(idx=idx, t=float(t), missing_cur=cur_path)
    A = read_ppm(base_path).astype(np.int16)
    B = read_ppm(cur_path).astype(np.int16)
    if A.shape != B.shape:
        return dict(idx=idx, t=float(t), shape_mismatch='%dx%d vs %dx%d' % (
            A.shape[1], A.shape[0], B.shape[1], B.shape[0]))
    diff = np.abs(A - B)
    lum_a = A.mean(axis=2)
    lum_b = B.mean(axis=2)
    return dict(idx=idx, t=float(t),
                base_mae=0.0,
                cur_mae=float(np.abs(lum_a - lum_b).mean()),
                delta=float(np.abs(lum_a - lum_b).mean()),
                max_diff=int(diff.max()) if diff.size else 0,
                diff_bytes=int(np.count_nonzero(diff)),
                mean_shift=float(lum_b.mean() - lum_a.mean()),
                width=int(A.shape[1]), height=int(A.shape[0]))


def main():
    argv = sys.argv[1:]
    as_json = '--json' in argv
    base_dir = argv[0]
    rows = []
    if '--pairs' in argv:
        pairs = json.load(open(argv[argv.index('--pairs') + 1], encoding='utf-8'))
        for p in pairs:
            t = p['t']
            rows.append(frame_row(p.get('idx', 0), t,
                                 os.path.join(base_dir, 't' + str(t), 'snap_0.ppm'),
                                 p['ppm']))
    else:
        run_dir, frames_csv = argv[1], argv[2]
        times = [x.strip() for x in frames_csv.split(',') if x.strip()]
        for i, t in enumerate(times):
            rows.append(frame_row(i, t,
                                  os.path.join(base_dir, 't' + t, 'snap_0.ppm'),
                                  os.path.join(run_dir, 'snap_%d.ppm' % i)))

    if as_json:
        print(json.dumps(rows, ensure_ascii=False))
        return

    print('%-4s %8s %9s %9s %9s %9s %11s %10s' %
          ('idx', 't', 'base_mae', 'cur_mae', 'delta', 'max_diff', 'diff_bytes', 'mean_shift'))
    for r in rows:
        if r.get('missing_base'):
            print('%-4d %8.3f  (基线缺帧: %s)' % (r['idx'], r['t'], r['missing_base']))
        elif r.get('missing_cur'):
            print('%-4d %8.3f  (本次缺帧: %s)' % (r['idx'], r['t'], r['missing_cur']))
        elif 'shape_mismatch' in r:
            print('%-4d %8.3f  (尺寸不一致 %s)' % (r['idx'], r['t'], r['shape_mismatch']))
        else:
            print('%-4d %8.3f %9.4f %9.4f %9.4f %9d %11d %10.2f' %
                  (r['idx'], r['t'], r['base_mae'], r['cur_mae'], r['delta'],
                   r['max_diff'], r['diff_bytes'], r['mean_shift']))


if __name__ == '__main__':
    main()

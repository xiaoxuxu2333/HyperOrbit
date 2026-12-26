"""逐帧逐砖对拍：原版真值 vs 我方 `[TilePos]` 日志。

真值：
  `<真值目录>\\tiles.csv` —— 探针逐帧逐砖 dump（`n,idx,worldx,worldy,rotz,scalex,scaley,...`），
  `n` 是本次 dump 的行号，和同目录 `frames.csv` 的 `n` 一一对应；
  `<真值目录>\\frames.csv` —— `n` ↔ 歌内时间 `t`；
  `<真值目录>\\r_index.txt` —— 帧号 ↔ `grabSong`（实际抓帧那一刻的歌内时间）。

口径：
  - 单位折成**砖**：世界单位 ÷ 1.5（`tileSize`）。
  - 对拍时刻用 **grabSong**（= `frames.csv` 的 `t`），我方取同一刻最近的 `[TilePos]` 块（容差 4 ms，配不上单列计数）。
    用 `vt`（请求时间）会整体早 ~10 ms：首帧 vt=1.0267 而真值帧实际在 1.0373。
  - 角度差折到 ±180°（真值用 180 / -180 表示同一朝向）。

注意：**不要**用 `temp\\N_core_data\\data_full\\tiles.csv` 当本谱真值 —— 那是另一张长谱（N 全曲）的 dump，
`n` 是全局帧号、每帧只 dump 视野窗口的砖，与本谱的 7 砖对不上（实测错位到 1.4 砖）。

用法：
  python tools\\cmp_tiles.py <真值目录> <我方日志> [砖号 lo,hi] [每帧明细行数]
"""

import math
import os
import re
import sys

TILE_WORLD = 1.5
PAIR_TOL = 0.004
BRICK_TOL = 0.02

OURS_RE = re.compile(
    r"\[TilePos\]\s+(\d+)\s+(-?[\d.]+)\s+(-?[\d.]+)\s+rot=(-?[\d.]+)\s+sc=(-?[\d.]+)\s+a=(-?[\d.]+)\s+t=([\d.]+)")


def _wrap(deg):
    return (deg + 180.0) % 360.0 - 180.0


def read_index(truth_dir):
    """r_index.txt -> {frame: grabSong}（缺 grabSong 时退用第 2 列 vt）。"""
    out = {}
    path = os.path.join(truth_dir, "r_index.txt")
    if not os.path.exists(path):
        return out
    with open(path, encoding="utf-8", errors="ignore") as f:
        for line in f:
            p = line.rstrip("\n").split("\t")
            if len(p) < 2:
                continue
            try:
                t = float(p[1])
            except ValueError:
                continue
            m = re.search(r"grabSong=([\d.]+)", line)
            if m:
                t = float(m.group(1))
            out[int(p[0])] = t
    return out


def read_frames(truth_dir):
    """frames.csv -> [(n, t)]。"""
    out = []
    path = os.path.join(truth_dir, "frames.csv")
    if not os.path.exists(path):
        return out
    with open(path, encoding="utf-8", errors="ignore") as f:
        for line in f:
            if line.startswith("#"):
                continue
            p = line.split(",")
            if len(p) < 2:
                continue
            try:
                out.append((int(p[0]), float(p[1])))
            except ValueError:
                continue
    return out


def read_tiles(path):
    """tiles.csv -> {n: {idx: (x, y, rot, sx)}}，坐标 ÷1.5 折成砖。"""
    data = {}
    with open(path, encoding="utf-8", errors="ignore") as f:
        for line in f:
            if line.startswith("#"):
                continue
            p = line.split(",")
            if len(p) < 7:
                continue
            try:
                data.setdefault(int(p[0]), {})[int(p[1])] = (
                    float(p[2]) / TILE_WORLD, float(p[3]) / TILE_WORLD, float(p[4]), float(p[5]))
            except ValueError:
                continue
    return data


def read_ours(log_path):
    """`[TilePos]` 行 -> {t: {idx: (x, y, rot, sc)}}。"""
    blocks = {}
    with open(log_path, encoding="utf-8", errors="ignore") as f:
        for line in f:
            m = OURS_RE.search(line)
            if not m:
                continue
            blocks.setdefault(round(float(m.group(7)), 4), {})[int(m.group(1))] = (
                float(m.group(2)), float(m.group(3)), float(m.group(4)), float(m.group(5)))
    return blocks


def nearest(seq, t):
    return min(seq, key=lambda k: abs(k - t))


def main(argv):
    if len(argv) < 3:
        raise SystemExit(__doc__)
    truth_dir, log_path = argv[1], argv[2]
    lo, hi = (int(x) for x in (argv[3] if len(argv) > 3 else "0,6").split(","))
    show = int(argv[4]) if len(argv) > 4 else 0

    tiles_csv = os.path.join(truth_dir, "tiles.csv")
    if not os.path.exists(tiles_csv):
        raise SystemExit("真值目录没有 tiles.csv：%s（探针要开 framedump=1）" % truth_dir)
    frames = read_index(truth_dir)
    n_of_t = read_frames(truth_dir)
    if not frames:
        raise SystemExit("真值目录缺 r_index.txt：%s" % truth_dir)
    if not n_of_t:
        raise SystemExit("真值目录缺 frames.csv：%s" % truth_dir)
    tiles = read_tiles(tiles_csv)
    ours = read_ours(log_path)
    if not ours:
        raise SystemExit("日志里没有 [TilePos] 行：%s（我方要开 HYPERORBIT_TILEPOS）" % log_path)
    ts = [t for _, t in n_of_t]
    ot = sorted(ours)

    rows, missing, unpaired = [], 0, 0
    mx = (0.0, None)
    mrot = (0.0, None)
    msc = 0.0
    sdp = 0.0
    over = 0
    for k in sorted(frames):
        if not (os.path.exists(os.path.join(truth_dir, "r_%05d.png" % k)) or
                os.path.exists(os.path.join(truth_dir, "r_%05d.raw" % k))):
            continue                                     # 该帧没像素 → 不参与
        nt = frames[k]
        n = n_of_t[ts.index(nearest(ts, nt))][0]
        truth = tiles.get(n)
        if not truth:
            missing += 1
            continue
        okey = nearest(ot, nt)
        if abs(okey - nt) > PAIR_TOL:
            unpaired += 1
            continue
        mine = ours[okey]
        fdp = frot = fsc = 0.0
        for idx in range(lo, hi + 1):
            if idx not in truth or idx not in mine:
                continue
            tx, ty, trot, tsx = truth[idx]
            ox, oy, orot, osc = mine[idx]
            fdp = max(fdp, math.hypot(ox - tx, oy - ty))
            frot = max(frot, abs(_wrap(orot - trot)))
            if tsx:
                fsc = max(fsc, abs(osc - abs(tsx)))
        sdp += fdp
        if fdp > mx[0]:
            mx = (fdp, (k, nt))
        if frot > mrot[0]:
            mrot = (frot, (k, nt))
        msc = max(msc, fsc)
        over += 1 if fdp > BRICK_TOL else 0
        rows.append((k, nt, fdp, frot, fsc))

    if not rows:
        raise SystemExit("没有可配对的帧（查 r_index.txt / frames.csv / 日志时间轴）")
    # 位置/角度逐帧全为 0 时 mx/mrot 的初值 (0.0, None) 不会被刷新（直线谱实测），
    #   这里补一个占位，免得打印 max 时下标 None 崩掉。
    if mx[1] is None:
        mx = (0.0, (rows[0][0], rows[0][1]))
    if mrot[1] is None:
        mrot = (0.0, (rows[0][0], rows[0][1]))
    print("配对帧 %d（缺真值 %d、配不上 %d）  砖号 %d..%d"
          % (len(rows), missing, unpaired, lo, hi))
    print("max|dp|=%.4f 砖 @f%d t=%.3f   mean|dp|=%.4f   超 %.2f 砖的帧 %d/%d"
          % (mx[0], mx[1][0], mx[1][1], sdp / len(rows), BRICK_TOL, over, len(rows)))
    print("max|drot|=%.2f° @f%d   max|dsc|=%.3f"
          % (mrot[0], mrot[1][0] if mrot[1] else -1, msc))
    for k, nt, fdp, frot, fsc in rows[:show]:
        print("  f%-4d t=%.3f  dp=%.4f  drot=%.2f  dsc=%.3f" % (k, nt, fdp, frot, fsc))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))

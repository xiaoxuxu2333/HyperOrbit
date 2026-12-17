r"""BURN 24 帧原版对拍（正式复现脚本）。

口径：
- 原版 raw 来自 temp\baselines\orig\BURN_true，RGB24 1920x1080，bottom-up，先 vflip；
- 我方 PPM 来自 temp\burn_24_cur\t<N>\snap_0.ppm，1920x1080；
- 原版 activeColorSpace=Gamma，探针 encode=1 已做一次 linear→sRGB，
  因此这里对 PPM 做标准 sRGB 编码（不是 pow(1/1.8)，也不乘 0.715）；
- 1:1 对拍，只掩掉 5 个 HUD 残留矩形。
"""
import glob
import os
import re

import numpy as np
from PIL import Image

ROOT = r"D:\HyperOrbit"
ORIG = os.path.join(ROOT, r"temp\baselines\orig\BURN_true")
OURS = os.path.join(ROOT, r"temp\burn_24_cur")
SHOTS = [3, 5, 7, 9, 11, 14, 26, 38, 50, 52, 56, 60, 62, 64,
         74, 86, 98, 110, 112, 115, 118, 121, 122, 130]

MASK = np.ones((1080, 1920), bool)
for x0, y0, x1, y1 in [
    (0, 0, 430, 125),
    (1600, 0, 1920, 300),
    (520, 20, 1400, 70),
    (760, 60, 1160, 225),
    (760, 940, 1330, 1060),
]:
    MASK[y0:y1, x0:x1] = False


def find_raw(t):
    best = None
    for f in glob.glob(os.path.join(ORIG, "*.raw")):
        m = re.search(r"_at([0-9]+)_[0-9]+\.raw$", os.path.basename(f))
        if not m:
            continue
        tt = int(m.group(1))
        if best is None or abs(tt - t) < abs(best[1] - t):
            best = (f, tt)
    if best is None:
        raise FileNotFoundError(f"no raw near t={t}")
    return best[0]


def load_raw(f):
    return np.fromfile(f, dtype=np.uint8)[:1920 * 1080 * 3].reshape(
        1080, 1920, 3)[::-1].astype(np.float32)


def srgb8(x):
    x = np.clip(x, 0.0, 255.0) / 255.0
    return np.where(x <= 0.0031308,
                    12.92 * x,
                    1.055 * np.power(x, 1.0 / 2.4) - 0.055) * 255.0


rows = []
for t in SHOTS:
    a = load_raw(find_raw(t))
    b = np.asarray(Image.open(os.path.join(OURS, f"t{t}", "snap_0.ppm")).convert("RGB")).astype(np.float32)
    c = srgb8(b)
    mae = float(np.abs(a.mean(2) - c.mean(2))[MASK].mean())
    rows.append((t, mae))
    print(f"{t}\t{mae:.2f}")

out = os.path.join(ROOT, r"temp\burn24_mae_true.txt")
with open(out, "w", encoding="utf-8") as fp:
    for t, v in rows:
        fp.write(f"{t}\t{v:.2f}\n")
vals = [v for _, v in rows]
print("mean", round(float(np.mean(vals)), 2),
      "median", round(float(np.median(vals)), 2),
      "max", round(float(np.max(vals)), 2), "->", out)

"""OrbitProbe .raw -> .png 规范转换器（唯一入口，2026-12-20）。

OrbitProbe 用 Unity `Texture2D.ReadPixels` + `GetRawTextureData()` 落盘，行序**自下而上**
（`GetPixels32()[0]` = 左下），直接 `reshape(h,w,3)` 就是上下颠倒的图。
见 docs\\工程记忆.md 第 17 条 / docs\\错误清单.md E038、E050。
本脚本固定 `[::-1]`，尺寸取 sidecar `<stem>.raw.txt` 里的 "W H RGB24"，不再硬编码 1920x1080。

用法：
  python tools\\raw2png.py <raw> [<png>]                单张
  python tools\\raw2png.py --dir <目录>                 目录内全部 *.raw -> *.png
  python tools\\raw2png.py --dir <目录> --scale 1280    另存 <stem>_1280.png 预览

作为模块：
  from raw2png import load_raw
  img = load_raw(path)      # -> PIL.Image（已校正朝向）
"""
import os
import sys

import numpy as np
from PIL import Image


def _size_of(raw_path):
    txt = raw_path + ".txt"
    if os.path.exists(txt):
        with open(txt, "r", encoding="utf-8", errors="ignore") as f:
            parts = f.readline().split()
        if len(parts) >= 2:
            try:
                return int(parts[0]), int(parts[1])
            except ValueError:
                pass
    n = os.path.getsize(raw_path) // 3
    for w in (1920, 1600, 1280, 2560):
        h = n // w
        if w * h == n and abs(w / h - 16 / 9) < 0.05:
            return w, h
    raise SystemExit("无法推断尺寸: %s (%d bytes)" % (raw_path, os.path.getsize(raw_path)))


def load_raw(raw_path):
    w, h = _size_of(raw_path)
    a = np.fromfile(raw_path, dtype=np.uint8)
    need = w * h * 3
    if a.size < need:
        raise SystemExit("%s 只有 %d B，需要 %d B (%dx%d RGB24)" % (raw_path, a.size, need, w, h))
    return Image.fromarray(a[:need].reshape(h, w, 3)[::-1])


def convert(raw_path, png_path=None, scale=None):
    img = load_raw(raw_path)
    if scale:
        w = int(scale)
        img = img.resize((w, int(img.height * w / img.width)), Image.BOX)
        if png_path is None:
            stem, _ = os.path.splitext(raw_path)
            png_path = "%s_%d.png" % (stem, w)
    if png_path is None:
        png_path = os.path.splitext(raw_path)[0] + ".png"
    img.save(png_path)
    return png_path


def main(argv):
    scale = None
    if "--scale" in argv:
        i = argv.index("--scale")
        scale = argv[i + 1]
        argv = argv[:i] + argv[i + 2:]
    if "--dir" in argv:
        d = argv[argv.index("--dir") + 1]
        n = 0
        for name in sorted(os.listdir(d)):
            if name.lower().endswith(".raw"):
                convert(os.path.join(d, name), None, scale)
                n += 1
        print("converted %d raw -> png in %s" % (n, d))
        return 0
    if not argv:
        print(__doc__)
        return 1
    print(convert(argv[0], argv[1] if len(argv) > 1 else None, scale))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

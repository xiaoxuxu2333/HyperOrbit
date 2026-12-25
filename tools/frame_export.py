"""逐帧 PNG 导出 + 并排图 + 联络表（对拍工具的出口，2026-12-24）。

为什么单独一个脚本：这套"真值 png / 我方 png / 并排图 / 联络表"的组合原先写在
temp\\usr_filt\\fx\\mkframes.py 里，路径与帧数（N=145、1920x1080）全硬编码，换谱就得改代码。
这里全部走参数，帧数从实际文件数推，尺寸从 sidecar 推。

输入约定（由 tools\\repro_60fps.ps1 产出）：
  <truth>/r_00000.raw + r_00000.raw.txt   OrbitProbe 帧（行序自下而上，交由 raw2png 校正）
  <truth>/r_index.txt                     idx<TAB>vt<TAB>...（可缺）
  <ours>/snap_0.ppm ...                   我方 --snap 输出（PPM/PGM/PNG 都认）

用法：
  python tools\\frame_export.py --truth temp\\Nintro1_60px --ours temp\\usr_filt\\fx\\out_60px2
  python tools\\frame_export.py --truth <d> --ours <d> --out <d> --width 960 --no-video --keep-raw

输出（默认写到 --truth 目录）：
  truth_png/t_000.png   我方 ours_png/o_000.png   并排 sbs/sbs_000.png
  sheet.png（8 帧联络表）  index.csv（k,t_truth,t_ours,各图路径）
  sbs.mp4 / truth.mp4 / ours.mp4（有 ffmpeg 时）
"""
import argparse
import csv
import os
import re
import subprocess
import sys

from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from raw2png import load_raw  # noqa: E402  行列序校正的唯一入口


def find_font(size=24):
    for p in (r"C:\Windows\Fonts\msyh.ttc", r"C:\Windows\Fonts\simhei.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"):
        if os.path.exists(p):
            try:
                return ImageFont.truetype(p, size)
            except Exception:
                pass
    return ImageFont.load_default()


def find_ffmpeg():
    cand = [os.environ.get("FFMPEG"), "ffmpeg",
            r"D:\ffmpeg-2025-08-20-git-4d7c609be3-full_build\bin\ffmpeg.exe"]
    for c in cand:
        if not c:
            continue
        if os.path.sep in c or "/" in c:
            if os.path.exists(c):
                return c
        else:
            return c  # 交给 PATH 解析，失败由调用方看 rc
    return None


def truth_frames(d):
    """按 idx 排序的真值帧（png 优先，缺 png 就现转 raw）。"""
    out = {}
    for name in sorted(os.listdir(d)):
        m = re.match(r"r_(\d+)\.(png|raw)$", name, re.I)
        if not m:
            continue
        k = int(m.group(1))
        png = os.path.join(d, "r_%05d.png" % k)
        if m.group(2).lower() == "png":
            out[k] = png
        elif k not in out:
            if os.path.exists(png):
                out[k] = png
            else:
                out[k] = ("raw", os.path.join(d, name))
    return out


def ours_frames(d):
    out = {}
    if not d or not os.path.isdir(d):
        return out
    for name in sorted(os.listdir(d)):
        m = re.match(r"snap_(\d+)\.(ppm|pgm|png)$", name, re.I)
        if m:
            out[int(m.group(1))] = os.path.join(d, name)
    return out


def read_index(d):
    """r_index.txt: idx<TAB>vt<TAB>res<TAB>grabSong=...

    时间取 **grabSong**（实际抓帧的歌内时间，等于 frames.csv 的 t），不是 vt（请求时间）；
    两者首帧差 ~10 ms，混用会让并排图与数字对拍整体错位。
    """
    vts, res = {}, None
    p = os.path.join(d, "r_index.txt")
    if os.path.exists(p):
        with open(p, encoding="utf-8", errors="ignore") as f:
            for line in f:
                parts = line.rstrip("\n").split("\t")
                if len(parts) < 2:
                    continue
                t = None
                try:
                    t = float(parts[1])
                except ValueError:
                    pass
                m = re.search(r"grabSong=([\d.]+)", line)
                if m:
                    t = float(m.group(1))
                if t is not None:
                    vts[int(parts[0])] = t
                if res is None and len(parts) >= 3 and re.match(r"^\d+x\d+$", parts[2].strip()):
                    res = parts[2].strip()
    return vts, res


def read_ours_ts(log):
    """我方每帧 t：日志里两种写法都认（`Captured ...snap_12.ppm (t=1.20s)` / `snap 12: t=1.20s`）。"""
    ts = {}
    if not log or not os.path.exists(log):
        return ts
    pat_a = re.compile(r"snap_(\d+)\.(?:ppm|png)\D+?t=([\d.]+)")
    pat_b = re.compile(r"snap (\d+):\s*t=([\d.]+)")
    with open(log, encoding="utf-8", errors="ignore") as f:
        for line in f:
            for pat in (pat_a, pat_b):
                m = pat.search(line)
                if m:
                    ts[int(m.group(1))] = float(m.group(2))
                    break
    return ts


def open_any(path):
    if isinstance(path, tuple):
        return load_raw(path[1])
    return Image.open(path).convert("RGB")


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--truth", required=True, help="真值帧目录（r_*）")
    ap.add_argument("--ours", default=None, help="我方 --snap 输出目录（snap_*）")
    ap.add_argument("--out", default=None, help="输出根目录，默认同 --truth")
    ap.add_argument("--width", type=int, default=960, help="单幅宽度，默认 960")
    ap.add_argument("--log", default=None, help="我方运行日志，用于取每帧 t（日志只有 2 位小数）")
    ap.add_argument("--times", default=None, help="我方 --snap 用的时间 csv，按 idx 直接给出 4 位小数的目标 t（优先于 --log）")
    ap.add_argument("--sheet-count", type=int, default=8, help="联络表帧数")
    ap.add_argument("--no-video", action="store_true")
    ap.add_argument("--keep-raw", action="store_true", help="保留 .raw（默认转完 png 就删）")
    a = ap.parse_args(argv)

    out = a.out or a.truth
    truth_dir, ours_dir = a.truth, a.ours
    t_frames, o_frames = truth_frames(truth_dir), ours_frames(ours_dir)
    if not t_frames:
        raise SystemExit("真值目录里没有 r_*.png / r_*.raw: %s" % truth_dir)

    vts, res = read_index(truth_dir)
    ots = read_ours_ts(a.log)
    tgt = []
    if a.times and os.path.exists(a.times):
        for tok in open(a.times, encoding="utf-8-sig").read().replace("\n", ",").split(","):
            tok = tok.strip()
            if tok:
                tgt.append(float(tok))
                ots[len(tgt) - 1] = tgt[-1]   # 目标时间优先：日志只给 2 位小数
    tt = sorted(t_frames)
    if o_frames and len(o_frames) != len(tt):
        print("[warn] 帧数不等：真值 %d / 我方 %d —— 按 idx 取交集" % (len(tt), len(o_frames)))
    keys = [k for k in tt if not o_frames or k in o_frames]
    if not keys:
        raise SystemExit("真值与我方帧没有重合 idx")

    W, H = a.width, max(1, int(a.width * (9 / 16)))
    if res:
        rw, rh = (int(x) for x in res.split("x"))
        H = max(1, int(round(a.width * rh / rw)))
    GAP = 4
    d_truth = os.path.join(out, "truth_png")
    d_ours = os.path.join(out, "ours_png")
    d_sbs = os.path.join(out, "sbs")
    for d in (d_truth, d_ours, d_sbs):
        os.makedirs(d, exist_ok=True)
    font = find_font(max(14, H // 22))

    rows, used_raw = [], []
    for k in keys:
        src = t_frames[k]
        ti = open_any(src)
        if isinstance(src, tuple):
            used_raw.append(src[1])
            # 顺手把 png 落回真值目录：这样 -SkipTruth 复跑、看单帧、别人接手都不用再解 raw
            ti.save(os.path.join(truth_dir, "r_%05d.png" % k))
        ti = ti.resize((W, H), Image.LANCZOS)
        tp = os.path.join(d_truth, "t_%03d.png" % k)
        ti.save(tp)

        op = None
        if o_frames:
            oi = open_any(o_frames[k]).resize((W, H), Image.LANCZOS)
            op = os.path.join(d_ours, "o_%03d.png" % k)
            oi.save(op)
            cv = Image.new("RGB", (W * 2 + GAP, H), (20, 20, 20))
            cv.paste(ti, (0, 0))
            cv.paste(oi, (W + GAP, 0))
            dr = ImageDraw.Draw(cv)
            bar = max(16, H // 18)
            dr.rectangle([0, 0, W - 1, bar], fill=(0, 0, 0))
            dr.rectangle([W + GAP, 0, W * 2 + GAP - 1, bar], fill=(0, 0, 0))
            tv = vts.get(k)
            oT = ots.get(k)
            dr.text((8, 2), "ADOFAI  t=%.4fs  f%d" % (tv if tv is not None else 0.0, k), fill=(120, 255, 120), font=font)
            dr.text((W + GAP + 8, 2), "HyperOrbit  t=%.4fs  f%d" % (oT if oT is not None else (tv or 0.0), k),
                    fill=(120, 200, 255), font=font)
            sp = os.path.join(d_sbs, "sbs_%03d.png" % k)
            cv.save(sp)
        else:
            sp = ""
        rows.append([k, "%.4f" % vts.get(k, 0.0), "%.4f" % ots.get(k, 0.0), tp, op or "", sp])

    with open(os.path.join(out, "index.csv"), "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["frame", "t_truth", "t_ours", "truth_png", "ours_png", "sbs_png"])
        w.writerows(rows)

    if not a.keep_raw:
        # 该目录下所有 r_*.raw / .raw.txt 都已转成 png（含本轮用不到的多余帧），一并清掉省 6.2 MB/帧
        n = 0
        for name in os.listdir(truth_dir):
            if re.match(r"r_\d+\.raw(\.txt)?$", name, re.I):
                os.remove(os.path.join(truth_dir, name))
                n += 1
        if n:
            print("[raw] 转完即删 %d 个 .raw/.txt（要保留加 --keep-raw）" % n)

    if rows and rows[0][5]:
        n = a.sheet_count
        step = max(1, len(rows) // n)
        pick = [rows[i][0] for i in range(0, len(rows), step)][:n]
        thumb_w = 700
        th = max(1, int(H * thumb_w / (W * 2 + GAP)))
        cols = min(4, len(pick)) or 1
        rows_n = (len(pick) + cols - 1) // cols
        sheet = Image.new("RGB", (cols * thumb_w + (cols - 1) * 6, rows_n * th + (rows_n - 1) * 6), (25, 25, 25))
        for i, k in enumerate(pick):
            p = os.path.join(d_sbs, "sbs_%03d.png" % k)
            if os.path.exists(p):
                r_, c_ = divmod(i, cols)
                sheet.paste(Image.open(p).resize((thumb_w, th), Image.LANCZOS), (c_ * (thumb_w + 6), r_ * (th + 6)))
        sheet.save(os.path.join(out, "sheet.png"))
        print("sheet %dx%d (%d 帧)" % (sheet.width, sheet.height, len(pick)))

    print("frames=%d  png=%d  sbs=%d  out=%s" % (len(rows), len(rows), len(rows) if rows[0][5] else 0, out))

    if not a.no_video and rows and rows[0][5]:
        ff = find_ffmpeg()
        if ff:
            for name, src, pat in (("sbs", d_sbs, "sbs_%03d.png"), ("truth", d_truth, "t_%03d.png"),
                                   ("ours", d_ours, "o_%03d.png")):
                dst = os.path.join(out, name + ".mp4")
                r = subprocess.run([ff, "-y", "-loglevel", "error", "-framerate", "60",
                                    "-i", os.path.join(src, pat), "-c:v", "libx264", "-pix_fmt", "yuv420p",
                                    "-crf", "18", dst], capture_output=True, text=True)
                print(" %s.mp4 rc=%d %s" % (name, r.returncode, os.path.getsize(dst) if os.path.exists(dst) else "-"))
        else:
            print("[warn] 没找到 ffmpeg，跳过 mp4（可用 FFMPEG 环境变量指定）")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

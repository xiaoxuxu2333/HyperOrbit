# tests\filter_gate.py —— 基于 tests\charts\filter_dump\ 离线原版真值的单滤镜对拍门禁
#
# 用法：
#   python tests\filter_gate.py                          # 对比 tests\filter_gate_baseline.json 防回退
#   python tests\filter_gate.py --filter Color_Invert    # 只跑匹配子串的单支/多支
#   python tests\filter_gate.py --update-baseline        # 全量跑批并重写 tests\filter_gate_baseline.json
import argparse
import glob
import json
import os
import re
import shutil
import subprocess
import sys
import time
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CHARTS_DIR = os.path.join(ROOT, "tests", "charts", "filters")
DUMP_DIR = os.path.join(ROOT, "tests", "charts", "filter_dump")
BASELINE_PATH = os.path.join(ROOT, "tests", "filter_gate_baseline.json")
OURS_TMP = os.path.join(ROOT, "temp", "filter_gate_ours")
EXE_FAST = os.path.join(ROOT, "build", "HyperOrbit_fast.exe")
EXE_REL = os.path.join(ROOT, "build", "HyperOrbit.exe")


def load_ppm(path):
    with open(path, "rb") as f:
        magic = f.readline().strip()
        if magic != b"P6":
            raise ValueError(f"unsupported PPM magic {magic} in {path}")
        line = f.readline()
        while line.startswith(b"#"):
            line = f.readline()
        w, h = map(int, line.split())
        _maxv = int(f.readline().strip())
        data = np.frombuffer(f.read(w * h * 3), dtype=np.uint8)
    return data.reshape((h, w, 3))


def load_raw_rgb(path, w, h):
    expected = w * h * 3
    raw = open(path, "rb").read()
    if len(raw) != expected:
        raise ValueError(f"raw size {len(raw)} != {expected} ({path})")
    arr = np.frombuffer(raw, dtype=np.uint8).reshape((h, w, 3))
    return arr[::-1, :, :]


def parse_r_index(idx_path):
    times = []
    w, h = 1920, 1080
    with open(idx_path, "r", encoding="utf-8", errors="ignore") as f:
        for i, line in enumerate(f):
            if i == 0:
                m_res = re.search(r"(\d+)x(\d+)", line)
                if m_res:
                    w, h = int(m_res.group(1)), int(m_res.group(2))
            m_t = re.search(r"grabSong=([\d.]+)", line)
            if m_t:
                times.append(m_t.group(1))
            else:
                parts = line.strip().split("\t")
                if len(parts) >= 2 and re.match(r"^\d+(\.\d+)?$", parts[1]):
                    times.append(parts[1])
    return w, h, times


def extract_timex(dump_sub, times):
    fx_files = sorted(glob.glob(os.path.join(dump_sub, "r_*_fx.txt")))
    if not fx_files or not times:
        return ""
    def read_tx(p):
        txt = open(p, "r", encoding="utf-8", errors="ignore").read()
        for pat in (r"\[MAT\][^\n]*?_TimeX=([0-9.eE+-]+)", r"\[CMP\][^\n]*?enabled=True[^\n]*?\[privTimeX\]=([0-9.eE+-]+)"):
            m = re.search(pat, txt)
            if m:
                return float(m.group(1))
        return None
    tx0 = read_tx(fx_files[0])
    if tx0 is None:
        return ""
    tx_last = read_tx(fx_files[-1]) if len(fx_files) > 1 else None
    t0 = float(times[0])
    t_last = float(times[-1])
    rate = 1.0
    if tx_last is not None and t_last > t0 and tx_last >= tx0:
        rate = (tx_last - tx0) / (t_last - t0)
    return f"{t0:.6f}:{tx0:.6f}:{rate:.6f}"


def eval_one(stem, exe_path, lock_timex=False):
    dump_sub = os.path.join(DUMP_DIR, stem)
    chart_path = os.path.join(CHARTS_DIR, f"{stem}.adofai")
    idx_path = os.path.join(dump_sub, "r_index.txt")
    if not os.path.exists(chart_path):
        return {"status": "ERROR", "error": f"missing chart {chart_path}"}
    if not os.path.exists(idx_path):
        return {"status": "ERROR", "error": f"missing r_index.txt in {dump_sub}"}

    w, h, times = parse_r_index(idx_path)
    if not times:
        return {"status": "ERROR", "error": "empty timestamps"}

    if os.path.exists(OURS_TMP):
        shutil.rmtree(OURS_TMP, ignore_errors=True)
    os.makedirs(OURS_TMP, exist_ok=True)

    env = os.environ.copy()
    env["HYPERORBIT_W"] = str(w)
    env["HYPERORBIT_H"] = str(h)
    env["HYPERORBIT_TILEPOS"] = "0,17"
    if lock_timex:
        lt = extract_timex(dump_sub, times)
        if lt:
            env["HYPERORBIT_LOCK_TIMEX"] = lt

    rc = subprocess.run(
        [exe_path, "--snap", chart_path, ",".join(times), OURS_TMP],
        cwd=ROOT,
        env=env,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.PIPE,
        text=True,
        timeout=90,
    )
    if rc.returncode != 0:
        return {"status": "ERROR", "error": f"snap rc={rc.returncode}: {rc.stderr[-200:]}"}

    raw_files = sorted(glob.glob(os.path.join(dump_sub, "r_*.raw")))
    snap_files = sorted(glob.glob(os.path.join(OURS_TMP, "snap_*.ppm")), key=lambda p: int(re.search(r"snap_(\d+)", p).group(1)))
    n = min(len(raw_files), len(snap_files))
    if n == 0:
        return {"status": "ERROR", "error": f"no frames: raw={len(raw_files)} snap={len(snap_files)}"}

    mean_ds = []
    max_ds = []
    gt8s = []
    for i in range(n):
        ref = load_raw_rgb(raw_files[i], w, h).astype(np.int16)
        cur = load_ppm(snap_files[i]).astype(np.int16)
        diff = np.abs(ref - cur)
        mean_ds.append(float(diff.mean()))
        max_ds.append(int(diff.max()))
        ch_max = diff.max(axis=2)
        gt8s.append(float((ch_max > 20.4).mean() * 100.0))

    mean_d = round(sum(mean_ds) / len(mean_ds), 4)
    max_d = max(max_ds)
    gt8 = round(sum(gt8s) / len(gt8s), 4)
    if mean_d <= 2.0 and gt8 == 0.0:
        status = "PASS_A"
    elif mean_d <= 5.0:
        status = "NEAR"
    else:
        status = "DIFF"
    return {"status": status, "meanD": mean_d, "max": max_d, "gt8": gt8, "frames": n}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--filter", default="", help="Substring filter for chart stem")
    ap.add_argument("--limit", type=int, default=0, help="Max charts to run")
    ap.add_argument("--release", action="store_true", help="Use build/HyperOrbit.exe")
    ap.add_argument("--lock-timex", action="store_true", help="Lock _TimeX phase from ground-truth dump")
    ap.add_argument("--only-baseline-diff", action="store_true", help="Only run charts whose baseline status is DIFF")
    ap.add_argument("--list-diff", action="store_true", help="Print all DIFF charts sorted by meanD descending")
    ap.add_argument("--update-baseline", action="store_true", help="Write tests/filter_gate_baseline.json")
    args = ap.parse_args()

    exe_path = EXE_REL if args.release else EXE_FAST
    if not os.path.exists(exe_path):
        print(f"FAIL: missing {exe_path}", file=sys.stderr)
        return 1
    if not os.path.isdir(DUMP_DIR):
        print(f"SKIP: missing {DUMP_DIR} (offline filter dump not present)")
        return 0

    stems = sorted(
        os.path.basename(os.path.dirname(p))
        for p in glob.glob(os.path.join(DUMP_DIR, "*", "done.txt"))
    )
    if args.filter:
        stems = [s for s in stems if args.filter.lower() in s.lower()]
    if args.limit > 0:
        stems = stems[:args.limit]

    baseline = {}
    if os.path.exists(BASELINE_PATH) and not args.update_baseline:
        baseline = json.load(open(BASELINE_PATH, "r", encoding="utf-8"))
    if args.only_baseline_diff and baseline:
        stems = [s for s in stems if baseline.get(s, {}).get("status") == "DIFF"]

    t0 = time.time()
    results = {}
    regressions = []
    counts = {"PASS_A": 0, "NEAR": 0, "DIFF": 0, "ERROR": 0}
    for idx, stem in enumerate(stems, 1):
        res = eval_one(stem, exe_path, lock_timex=args.lock_timex)
        results[stem] = res
        counts[res["status"]] = counts.get(res["status"], 0) + 1
        if args.filter or args.limit or res["status"] == "ERROR":
            print(f"[{idx}/{len(stems)}] {stem}: {res}", flush=True)
        elif idx % 25 == 0 or idx == len(stems):
            print(f"[{idx}/{len(stems)}] progress: {counts}", flush=True)
        if stem in baseline and res["status"] != "ERROR" and baseline[stem].get("status") != "ERROR":
            if res["meanD"] > baseline[stem]["meanD"] + 0.5:
                regressions.append((stem, baseline[stem]["meanD"], res["meanD"]))

    if os.path.exists(OURS_TMP):
        shutil.rmtree(OURS_TMP, ignore_errors=True)

    dt = time.time() - t0
    print(f"FILTER_GATE summary ({len(stems)} charts, {dt:.1f}s): {counts}")

    if args.list_diff:
        diffs = [(v["meanD"], v["gt8"], k) for k, v in results.items() if v.get("status") == "DIFF"]
        diffs.sort(reverse=True)
        print(f"DIFF_LIST ({len(diffs)}):")
        for md, g8, k in diffs:
            print(f"  {md:7.2f} {g8:6.2f}% {k}")

    if args.update_baseline:
        with open(BASELINE_PATH, "w", encoding="utf-8", newline="\n") as f:
            json.dump(results, f, indent=2, ensure_ascii=False, sort_keys=True)
        print(f"Updated baseline -> {BASELINE_PATH}")

    if regressions:
        print(f"FAIL: {len(regressions)} regression(s) vs baseline:")
        for s, b, c in regressions[:20]:
            print(f"  {s}: baseline meanD={b} -> current meanD={c}")
        return 1
    if counts["ERROR"] > 0:
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())

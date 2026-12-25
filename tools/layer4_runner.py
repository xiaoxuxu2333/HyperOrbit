#!/usr/bin/env python3
"""Resumable Layer-4 60fps pixel-diff batch runner."""
import argparse
import glob
import json
import os
import re
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RESULTS_PATH = os.path.join(ROOT, "docs", "layer4_results.json")
CHARTS_DIR = os.path.join(ROOT, "charts", "filters", "one")


def load_results():
    if os.path.exists(RESULTS_PATH):
        with open(RESULTS_PATH, "r", encoding="utf-8") as f:
            return json.load(f)
    return {}


def save_results(data):
    with open(RESULTS_PATH, "w", encoding="utf-8") as f:
        json.dump(data, f, ensure_ascii=False, indent=2)
        f.write("\n")


def cleanup_temp():
    for sub in ("l4_truth", "l4_ours"):
        p = os.path.join(ROOT, "temp", sub)
        if os.path.exists(p):
            shutil.rmtree(p, ignore_errors=True)
    subprocess.run(
        ["git", "checkout", "--", "tools/orbitprobe/cfg.txt"],
        cwd=ROOT,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )


def run_one(chart_name):
    chart_rel = os.path.join("charts", "filters", "one", chart_name)
    chart_abs = os.path.join(ROOT, chart_rel)
    if not os.path.exists(chart_abs):
        return {"status": "MISSING", "error": f"not found: {chart_rel}"}

    cleanup_temp()
    ps_cmd = (
        f'.\\tools\\repro_60fps.ps1 -Chart "{chart_rel}" '
        '-Truth "l4_truth" -Ours "temp\\l4_ours" -Log "temp\\l4_ours\\o.log" '
        '-Tiles "0,17" -From 17.0 -To 17.6 -NoVideo -NoCompare'
    )
    try:
        r1 = subprocess.run(
            ["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-Command", ps_cmd],
            cwd=ROOT,
            capture_output=True,
            text=True,
            timeout=120,
        )
    except subprocess.TimeoutExpired:
        cleanup_temp()
        return {"status": "TIMEOUT", "error": "repro_60fps timeout"}

    if r1.returncode != 0:
        err = (r1.stderr or r1.stdout or "").strip()[-400:]
        cleanup_temp()
        return {"status": "ERROR", "error": f"repro_60fps rc={r1.returncode}: {err}"}

    r2 = subprocess.run(
        [sys.executable, "temp/pixdiff2.py", "temp/l4_truth", "temp/l4_ours"],
        cwd=ROOT,
        capture_output=True,
        text=True,
        timeout=60,
    )
    out = (r2.stdout or "") + "\n" + (r2.stderr or "")
    cleanup_temp()

    m = re.search(
        r"平均\s+meanD=\s*([0-9.]+)\s+max=\s*([0-9]+)\s+>8%均值=\s*([0-9.]+)",
        out,
    )
    if not m:
        return {"status": "ERROR", "error": f"pixdiff2 parse failed: {out.strip()[-300:]}"}

    mean_d = float(m.group(1))
    max_d = int(m.group(2))
    gt8 = float(m.group(3))
    status = "PASS_A" if (mean_d <= 2.0 and gt8 == 0.0) else "REVIEW"
    return {"status": status, "meanD": mean_d, "max": max_d, "gt8": gt8}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--charts", nargs="*", help="Chart basenames under charts/filters/one/")
    ap.add_argument("--limit", type=int, default=0, help="Max charts to run")
    ap.add_argument("--force", action="store_true", help="Re-run even if already PASS_*")
    args = ap.parse_args()

    results = load_results()
    if args.charts:
        targets = args.charts
    else:
        targets = sorted(
            os.path.basename(p)
            for p in glob.glob(os.path.join(CHARTS_DIR, "*.adofai"))
            if os.path.basename(p) != "backup.adofai"
        )

    ran = 0
    summary = []
    for name in targets:
        cur = results.get(name)
        if not args.force and cur and str(cur.get("status", "")).startswith("PASS"):
            print(f"[SKIP] {name} ({cur['status']}, meanD={cur.get('meanD')})")
            continue
        if args.limit and ran >= args.limit:
            break
        print(f"[RUN ] {name} ...", flush=True)
        res = run_one(name)
        results[name] = res
        save_results(results)
        ran += 1
        print(f"[DONE] {name} -> {res}", flush=True)
        summary.append((name, res))

    print("\n=== BATCH SUMMARY ===")
    for name, res in summary:
        if "meanD" in res:
            print(
                f"  {res['status']:7s} meanD={res['meanD']:7.4f} max={res['max']:3d} >8%={res['gt8']:6.2f}%  {name}"
            )
        else:
            print(f"  {res['status']:7s} {res.get('error', '')}  {name}")


if __name__ == "__main__":
    main()

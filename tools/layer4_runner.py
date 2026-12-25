#!/usr/bin/env python3
"""Resumable Layer-4 60fps pixel-diff batch runner (supports --serve resident mode)."""
import argparse
import glob
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RESULTS_PATH = os.path.join(ROOT, "docs", "layer4_results.json")
CHARTS_DIR = os.path.join(ROOT, "charts", "filters", "one")
CFG_PATH = os.path.join(ROOT, "tools", "orbitprobe", "cfg.txt")
REQ_PATH = os.path.join(ROOT, "temp", "l4_req.txt")
CACHE_DIR = os.path.join(ROOT, "temp", "l4_truth_cache")
GAME_DIR = r"D:\Program Files (x86)\Steam\steamapps\common\A Dance of Fire and Ice"
GAME_EXE = os.path.join(GAME_DIR, "A Dance of Fire and Ice.exe")


def chart_sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def cache_dir_for(name):
    return os.path.join(CACHE_DIR, os.path.splitext(name)[0])


def get_cached_truth(chart_abs, name):
    cdir = cache_dir_for(name)
    meta_path = os.path.join(cdir, "cache_meta.json")
    idx_path = os.path.join(cdir, "r_index.txt")
    if not (os.path.exists(meta_path) and os.path.exists(idx_path)):
        return None
    try:
        with open(meta_path, "r", encoding="utf-8") as f:
            meta = json.load(f)
        if meta.get("sha256") != chart_sha256(chart_abs):
            return None
        frames = int(meta.get("frames", 0))
        if frames <= 0:
            return None
        pngs = glob.glob(os.path.join(cdir, "r_*.png"))
        if len(pngs) != frames:
            return None
        return cdir
    except (OSError, ValueError, TypeError):
        return None


def populate_truth_cache(truth_dir, chart_abs, name):
    if glob.glob(os.path.join(truth_dir, "r_*.raw")):
        subprocess.run([sys.executable, "tools/raw2png.py", "--dir", truth_dir], cwd=ROOT, check=True)
    for raw_p in glob.glob(os.path.join(truth_dir, "r_*.raw")):
        try:
            os.remove(raw_p)
        except OSError:
            pass
    idx_src = os.path.join(truth_dir, "r_index.txt")
    pngs = sorted(glob.glob(os.path.join(truth_dir, "r_*.png")))
    if not os.path.exists(idx_src) or not pngs:
        return
    cdir = cache_dir_for(name)
    if os.path.exists(cdir):
        shutil.rmtree(cdir, ignore_errors=True)
    os.makedirs(cdir, exist_ok=True)
    shutil.copy2(idx_src, os.path.join(cdir, "r_index.txt"))
    for p in pngs:
        shutil.copy2(p, os.path.join(cdir, os.path.basename(p)))
    meta = {
        "chart": name,
        "sha256": chart_sha256(chart_abs),
        "from": 17.0,
        "to": 17.6,
        "frames": len(pngs),
    }
    with open(os.path.join(cdir, "cache_meta.json"), "w", encoding="utf-8") as f:
        json.dump(meta, f, ensure_ascii=False, indent=2)
        f.write("\n")


def load_results():
    if os.path.exists(RESULTS_PATH):
        with open(RESULTS_PATH, "r", encoding="utf-8") as f:
            return json.load(f)
    return {}


def save_results(data):
    with open(RESULTS_PATH, "w", encoding="utf-8") as f:
        json.dump(data, f, ensure_ascii=False, indent=2)
        f.write("\n")


def cleanup_temp(extra_dirs=()):
    for sub in ("l4_truth", "l4_ours"):
        p = os.path.join(ROOT, "temp", sub)
        if os.path.exists(p):
            shutil.rmtree(p, ignore_errors=True)
    for p in extra_dirs:
        if p and os.path.exists(p):
            shutil.rmtree(p, ignore_errors=True)
    subprocess.run(
        ["git", "checkout", "--", "tools/orbitprobe/cfg.txt"],
        cwd=ROOT,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )


def stop_game():
    subprocess.run(
        ["powershell", "-NoProfile", "-Command", "Stop-Process -Name 'A Dance of Fire and Ice' -Force -ErrorAction SilentlyContinue"],
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )


def run_ours_and_diff(chart_rel, truth_dir):
    idx_path = os.path.join(truth_dir, "r_index.txt")
    if not os.path.exists(idx_path):
        return {"status": "ERROR", "error": f"missing r_index.txt in {truth_dir}"}

    # Convert any remaining raw files to png
    if glob.glob(os.path.join(truth_dir, "r_*.raw")):
        subprocess.run([sys.executable, "tools/raw2png.py", "--dir", truth_dir], cwd=ROOT, check=True)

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
    if not times:
        return {"status": "ERROR", "error": "no grabSong timestamps in r_index.txt"}

    ours_dir = os.path.join(ROOT, "temp", "l4_ours")
    if os.path.exists(ours_dir):
        shutil.rmtree(ours_dir, ignore_errors=True)
    os.makedirs(ours_dir, exist_ok=True)

    env = os.environ.copy()
    env["HYPERORBIT_W"] = str(w)
    env["HYPERORBIT_H"] = str(h)
    env["HYPERORBIT_TILEPOS"] = "0,17"

    ts = ",".join(times)
    exe_path = os.path.join(ROOT, "build", "HyperOrbit_fast.exe")
    r_exe = subprocess.run(
        [exe_path, "--snap", chart_rel, ts, ours_dir],
        cwd=ROOT,
        env=env,
        capture_output=True,
        text=True,
        timeout=90,
    )
    if r_exe.returncode != 0:
        return {"status": "ERROR", "error": f"HyperOrbit_fast rc={r_exe.returncode}: {r_exe.stderr[-250:]}"}

    r2 = subprocess.run(
        [sys.executable, "temp/pixdiff2.py", truth_dir, ours_dir],
        cwd=ROOT,
        capture_output=True,
        text=True,
        timeout=60,
    )
    out = (r2.stdout or "") + "\n" + (r2.stderr or "")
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


def run_one_restart(chart_name, use_cache=True, recache=False):
    chart_rel = os.path.join("charts", "filters", "one", chart_name)
    chart_abs = os.path.join(ROOT, chart_rel)
    if not os.path.exists(chart_abs):
        return {"status": "MISSING", "error": f"not found: {chart_rel}"}

    if use_cache and not recache:
        cached = get_cached_truth(chart_abs, chart_name)
        if cached:
            print(f"[CACH] {chart_name} ...", flush=True)
            res = run_ours_and_diff(chart_rel, cached)
            ours_dir = os.path.join(ROOT, "temp", "l4_ours")
            if os.path.exists(ours_dir):
                shutil.rmtree(ours_dir, ignore_errors=True)
            return res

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

    truth_dir = os.path.join(ROOT, "temp", "l4_truth")
    if glob.glob(os.path.join(truth_dir, "r_*.raw")):
        subprocess.run([sys.executable, "tools/raw2png.py", "--dir", truth_dir], cwd=ROOT, check=True)

    r2 = subprocess.run(
        [sys.executable, "temp/pixdiff2.py", "temp/l4_truth", "temp/l4_ours"],
        cwd=ROOT,
        capture_output=True,
        text=True,
        timeout=60,
    )
    out = (r2.stdout or "") + "\n" + (r2.stderr or "")

    m = re.search(
        r"平均\s+meanD=\s*([0-9.]+)\s+max=\s*([0-9]+)\s+>8%均值=\s*([0-9.]+)",
        out,
    )
    if not m:
        cleanup_temp()
        return {"status": "ERROR", "error": f"pixdiff2 parse failed: {out.strip()[-300:]}"}

    mean_d = float(m.group(1))
    max_d = int(m.group(2))
    gt8 = float(m.group(3))
    status = "PASS_A" if (mean_d <= 2.0 and gt8 == 0.0) else "REVIEW"
    res = {"status": status, "meanD": mean_d, "max": max_d, "gt8": gt8}
    if use_cache:
        populate_truth_cache(truth_dir, chart_abs, chart_name)
    cleanup_temp()
    return res


def wait_for_done(truth_dir, timeout_sec):
    done_path = os.path.join(truth_dir, "done.txt")
    t0 = time.time()
    while time.time() - t0 < timeout_sec:
        if os.path.exists(done_path):
            time.sleep(0.4)
            return True
        time.sleep(0.25)
    return False


def start_serve_game(first_chart_abs, first_truth_dir):
    stop_game()
    time.sleep(1.5)
    if os.path.exists(first_truth_dir):
        shutil.rmtree(first_truth_dir, ignore_errors=True)
    os.makedirs(first_truth_dir, exist_ok=True)
    if os.path.exists(REQ_PATH):
        os.remove(REQ_PATH)

    lines = [
        f"outdir={first_truth_dir}",
        f"chart={first_chart_abs}",
        "start=0",
        "shots=",
        "auto=1",
        "nohud=1",
        "nobloom=1",
        "dumpall=1",
        "dumpdeco=0",
        "format=raw",
        "encode=none",
        "exit=0",
        "rfps=60",
        "framedump=1",
        "rfrom=17.0",
        "rto=17.6",
        "coarse=0",
        "rserve=1",
        f"rreq={REQ_PATH}",
    ]
    with open(CFG_PATH, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    subprocess.Popen([GAME_EXE], cwd=GAME_DIR)


def run_serve_batch(targets, results, force, limit, use_cache=True, recache=False):
    summary = []
    ran = 0
    game_running = False

    for idx, name in enumerate(targets):
        cur = results.get(name)
        if not force and cur and str(cur.get("status", "")).startswith("PASS"):
            print(f"[SKIP] {name} ({cur['status']}, meanD={cur.get('meanD')})")
            continue
        if limit and ran >= limit:
            break

        chart_rel = os.path.join("charts", "filters", "one", name)
        chart_abs = os.path.join(ROOT, chart_rel)
        if not os.path.exists(chart_abs):
            res = {"status": "MISSING", "error": f"not found: {chart_rel}"}
            results[name] = res
            save_results(results)
            summary.append((name, res))
            continue

        if use_cache and not recache:
            cached = get_cached_truth(chart_abs, name)
            if cached:
                print(f"[CACH] {name} ...", flush=True)
                t_chart0 = time.time()
                res = run_ours_and_diff(chart_rel, cached)
                dt = time.time() - t_chart0
                ours_dir = os.path.join(ROOT, "temp", "l4_ours")
                if os.path.exists(ours_dir):
                    shutil.rmtree(ours_dir, ignore_errors=True)
                results[name] = res
                save_results(results)
                ran += 1
                print(f"[DONE] {name} ({dt:.1f}s) -> {res}", flush=True)
                summary.append((name, res))
                continue

        truth_dir = os.path.join(ROOT, "temp", f"l4_truth_{idx}")
        if os.path.exists(truth_dir):
            shutil.rmtree(truth_dir, ignore_errors=True)
        os.makedirs(truth_dir, exist_ok=True)

        print(f"[RUN ] {name} ...", flush=True)
        t_chart0 = time.time()
        if not game_running:
            start_serve_game(chart_abs, truth_dir)
            game_running = True
            ok = wait_for_done(truth_dir, 150)
        else:
            with open(REQ_PATH, "a", encoding="utf-8", newline="\n") as f:
                f.write(f"load\t{chart_abs}\t{truth_dir}\t17.0\t17.6\n")
            ok = wait_for_done(truth_dir, 90)
            if not ok:
                # Fallback: restart game once for this chart
                print(f"[WARN] {name} serve load timeout, restarting game...", flush=True)
                start_serve_game(chart_abs, truth_dir)
                ok = wait_for_done(truth_dir, 150)

        if not ok:
            res = {"status": "TIMEOUT", "error": "serve done.txt timeout"}
            stop_game()
            game_running = False
        else:
            res = run_ours_and_diff(chart_rel, truth_dir)
            if use_cache and res.get("status") not in ("TIMEOUT", "ERROR", "MISSING"):
                populate_truth_cache(truth_dir, chart_abs, name)

        dt = time.time() - t_chart0
        shutil.rmtree(truth_dir, ignore_errors=True)
        ours_dir = os.path.join(ROOT, "temp", "l4_ours")
        if os.path.exists(ours_dir):
            shutil.rmtree(ours_dir, ignore_errors=True)

        results[name] = res
        save_results(results)
        ran += 1
        print(f"[DONE] {name} ({dt:.1f}s) -> {res}", flush=True)
        summary.append((name, res))

    if game_running:
        try:
            with open(REQ_PATH, "a", encoding="utf-8", newline="\n") as f:
                f.write("quit\n")
            time.sleep(2.5)
        except OSError:
            pass
        stop_game()
    if os.path.exists(REQ_PATH):
        os.remove(REQ_PATH)
    cleanup_temp()
    return summary


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--charts", nargs="*", help="Chart basenames under charts/filters/one/")
    ap.add_argument("--limit", type=int, default=0, help="Max charts to run")
    ap.add_argument("--force", action="store_true", help="Re-run even if already PASS_*")
    ap.add_argument("--serve", action="store_true", help="Keep ADOFAI running and switch charts via load")
    ap.add_argument("--recache", action="store_true", help="Ignore existing truth cache and re-capture from ADOFAI")
    ap.add_argument("--no-cache", action="store_true", help="Do not read or write truth cache")
    args = ap.parse_args()

    use_cache = not args.no_cache
    results = load_results()
    if args.charts:
        targets = args.charts
    else:
        targets = sorted(
            os.path.basename(p)
            for p in glob.glob(os.path.join(CHARTS_DIR, "*.adofai"))
            if os.path.basename(p) != "backup.adofai"
        )

    if args.serve:
        summary = run_serve_batch(targets, results, args.force, args.limit, use_cache=use_cache, recache=args.recache)
    else:
        ran = 0
        summary = []
        for name in targets:
            cur = results.get(name)
            if not args.force and cur and str(cur.get("status", "")).startswith("PASS"):
                print(f"[SKIP] {name} ({cur['status']}, meanD={cur.get('meanD')})")
                continue
            if args.limit and ran >= args.limit:
                break
            if not (use_cache and not args.recache):
                print(f"[RUN ] {name} ...", flush=True)
            res = run_one_restart(name, use_cache=use_cache, recache=args.recache)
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

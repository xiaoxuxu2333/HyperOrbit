# -*- coding: utf-8 -*-
r"""gen_vs_post_audit.py —— 生成物(真值) ↔ post.hlsl 手写段 的批量静态对拍。

用法:
    python tools\gen_vs_post_audit.py [--out temp\audit\gen_vs_post_report.md] [--top 30]

做什么:
    1) 解析 src\systems\track\chart.h 的 enum FilterType，得到 名字 -> case 号
    2) 扫 src\shaders\gen_filters\FX_CameraFilterPack_*.hlsl（带真名的生成物）
    3) 在 src\shaders\post.hlsl 里定位同号 case 段（花括号配平）
    4) 比较两侧的「独特浮点常量」与「数学算子」集合，输出差异报告

判读:
    "仅生成物有" 的常量 = 手写段可能漏掉的硬编码（如 0.777778 / 0.111111 / 0.05）；
    "仅手写段有" 的常量 = 可能是我方补的近似；
    常量只是线索，最终仍要逐行对 asm（见 temp\audit\evidence_6565_*.md 的做法）。
"""
import argparse
import io
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CHART_H = os.path.join(ROOT, "src", "systems", "track", "chart.h")
POST = os.path.join(ROOT, "src", "shaders", "post.hlsl")
GEN = os.path.join(ROOT, "src", "shaders", "gen_filters")

# 这些常量太常见，两侧写法差异大（0/1/0.5 到处都是），不参与判读
# 注意用 norm_float 之后的规范形式（"0.0" 会被规范成 "0"）
COMMON = {"0", "1", "2", "3", "4", "0.5", "0.25", "10", "100",
          "0.1", "0.3", "0.05", "-1", "-2", "0.01", "1e-6", "1e-12", "0.0"}

# 只保留「真算子」。asint/asfloat 是位模式忠实翻译的副产物、mad/dot 是 asm 的
# 乘加/点积写法（手写会写成 a*b+c 和标量乘），这三类在两侧系统性不等，纯噪声。
OPS = ["round", "floor", "frac", "saturate", "lerp", "clamp", "sqrt",
       "rsqrt", "pow", "exp2", "log2", "exp", "log", "sin", "cos", "tan",
       "atan", "normalize", "length", "sign", "step", "smoothstep", "rcp", "abs"]

FLT = re.compile(r"(?<![\w.])-?\d+\.\d+(?:[eE][-+]?\d+)?")


def norm_float(s):
    try:
        v = round(float(s), 5)
    except ValueError:
        return s
    if v == 0.0:
        v = 0.0
    return ("%f" % v).rstrip("0").rstrip(".") or "0"


def consts(text):
    out = set()
    for m in FLT.finditer(text):
        v = norm_float(m.group(0))
        if v not in COMMON:
            out.add(v)
    return out


def ops(text):
    res = {}
    low = text
    for op in OPS:
        c = len(re.findall(r"(?<![\w])" + re.escape(op) + r"\s*\(", low))
        if c:
            res[op] = c
    return res


def parse_enum(path):
    src = io.open(path, encoding="utf-8", errors="replace").read()
    m = re.search(r"enum\s+(?:class\s+)?FilterType\b", src)
    if not m:
        sys.exit("找不到 enum FilterType")
    i = m.start()
    j = src.find("{", i)
    # 括号配平找到结束
    depth = 0
    k = j
    while k < len(src):
        if src[k] == "{":
            depth += 1
        elif src[k] == "}":
            depth -= 1
            if depth == 0:
                break
        k += 1
    body = src[j + 1:k]
    body = re.sub(r"//[^\n]*", "", body)
    body = re.sub(r"/\*.*?\*/", "", body, flags=re.S)
    names = []
    for part in body.split(","):
        p = part.strip()
        if not p:
            continue
        p = p.split("=")[0].strip()
        if not p:
            continue
        names.append(p)
    # 去掉尾部的 Count（它本身算一项，值为上一项+1，不作为滤镜）
    if names and names[-1] == "Count":
        names = names[:-1]
    return names


def parse_cases(path):
    """case 号 -> 段文本（含 fallthrough 链的合并体）"""
    src = io.open(path, encoding="utf-8", errors="replace").read()
    lines = src.split("\n")
    # 找出每个 "case N:" 的起始行
    starts = []
    for idx, ln in enumerate(lines):
        for m in re.finditer(r"\bcase\s+(\d+)\s*:", ln):
            starts.append((int(m.group(1)), idx))
    res = {}
    for n, (num, li) in enumerate(starts):
        end = starts[n + 1][1] if n + 1 < len(starts) else len(lines)
        seg = "\n".join(lines[li:end])
        res.setdefault(num, "")
        res[num] += seg
    return res


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default=os.path.join(ROOT, "temp", "audit", "gen_vs_post_report.md"))
    ap.add_argument("--top", type=int, default=0, help="只打印差异分最高的 N 支")
    args = ap.parse_args()

    names = parse_enum(CHART_H)
    idx = {nm: i for i, nm in enumerate(names)}
    # post.hlsl 的 `gk` 是「gen 批量通道」的相对序号：gk = int(gen_kind+0.5)，
    # 而 gen_kind 由 C++ 侧按 FilterType::GenFirst..Count-1 依次编号 1..N。
    # 所以 case 号 = 枚举索引 - idx(GenFirst)，不是枚举值本身（6.565 踩过这个坑）。
    if "GenFirst" not in idx:
        sys.exit("枚举里没有 GenFirst")
    gen_base = idx["GenFirst"]
    cases = parse_cases(POST)
    print("enum FilterType: %d 项；GenFirst=%d；post.hlsl: %d 个 case 段" % (len(names), gen_base, len(cases)))

    files = sorted(f for f in os.listdir(GEN)
                   if f.startswith("FX_CameraFilterPack") and f.endswith(".hlsl"))
    print("带真名生成物: %d 个" % len(files))

    rows = []
    unmapped = []
    for f in files:
        txt = io.open(os.path.join(GEN, f), encoding="utf-8", errors="replace").read()
        head = txt.split("\n")[0]
        m = re.search(r"//\s*(CameraFilterPack\w*?)_(\d+)\s+——", head)
        if not m:
            m2 = re.search(r"//\s*(\S+?)\s+——", head)
            base = m2.group(1) if m2 else f
            pass
        base = None
        mm = re.match(r"FX_(.+)_(\d+)\.hlsl$", f)
        if mm:
            base = mm.group(1)
        enum_name = base.replace("CameraFilterPackLegacy_", "").replace("CameraFilterPack_", "").replace("_", "") if base else f
        if enum_name not in idx:
            unmapped.append((f, enum_name + "（不在 FilterType 枚举里）"))
            continue
        cid = idx[enum_name] - gen_base
        if cid < 1:
            unmapped.append((f, "%s（枚举 %d，属 GenFirst 之前的老手写段，不走 gk 通道）"
                             % (enum_name, idx[enum_name])))
            continue
        if cid not in cases:
            unmapped.append((f, "%s -> case %d（post.hlsl 无此段）" % (enum_name, cid)))
            continue
        gen_c = consts(txt)
        post_c = consts(cases[cid])
        gen_o = ops(txt)
        post_o = ops(cases[cid])
        only_gen = sorted(gen_c - post_c, key=lambda s: float(s))
        only_post = sorted(post_c - gen_c, key=lambda s: float(s))
        op_only_gen = {k: v for k, v in gen_o.items() if post_o.get(k, 0) == 0}
        op_missing = {k: v for k, v in post_o.items() if gen_o.get(k, 0) == 0}
        # 高置信模式：真值用 round、手写却只有 floor（6.565 在 CellShading 上抓到过一模一样的一种）
        gf, gr = gen_o.get("floor", 0), gen_o.get("round", 0)
        pf, pr = post_o.get("floor", 0), post_o.get("round", 0)
        flag = ""
        if gr and pf and not pr:
            flag = "floor→round?"
        elif gf and pr and not pf:
            flag = "round→floor?"
        score = len(only_gen) + len(op_only_gen)
        rows.append(dict(f=f, name=enum_name, cid=cid, score=score, flag=flag,
                         only_gen=only_gen, only_post=only_post,
                         op_only_gen=op_only_gen, op_missing=op_missing,
                         gen_samples=txt.count(".Sample("),
                         post_samples=cases[cid].count("SceneColAt(")))

    rows.sort(key=lambda r: (-r["score"], r["cid"]))
    if args.top:
        rows = rows[:args.top]

    out = []
    out.append("# 生成物 ↔ post.hlsl 静态对拍报告\n")
    out.append("> 由 `tools\\gen_vs_post_audit.py` 生成。常量只是线索，最终以 asm 逐行为准。\n")
    out.append("对拍成功 %d 支；未映射 %d 支。\n" % (len(rows), len(unmapped)))
    out.append("差分 = (仅生成物有的独特常量数) + (仅生成物有的算子数)。\n")
    out.append("| 差分 | case | FilterType | 生成物采样 | 手写采样 | 仅生成物常量 | 仅生成物算子 |")
    out.append("| --- | --- | --- | --- | --- | --- | --- |")
    for r in rows:
        out.append("| %d | %d | %s | %d | %d | %s | %s |" % (
            r["score"], r["cid"], r["name"], r["gen_samples"], r["post_samples"],
            " ".join(r["only_gen"][:8]) or "—",
            " ".join("%s×%d" % (k, v) for k, v in r["op_only_gen"].items()) or "—"))
    out.append("")
    flagged = [r for r in rows if r["flag"]]
    out.append("\n## 高置信候选：floor/round 冲突（%d 支）\n" % len(flagged))
    out.append("真值有 `round_ni` 而手写段只有 `floor`（或反之）——6.565 在 CellShading 上抓到的正是这一类：\n"
               "量化边界差半级、方向恒定。逐支核 asm 里那条指令的下标即可定位。\n")
    out.append("| case | FilterType | 标记 | 生成物 floor/round |")
    out.append("| --- | --- | --- | --- |")
    for r in flagged:
        out.append("| %d | %s | %s | 见 %s |" % (r["cid"], r["name"], r["flag"], r["f"]))
    out.append("")
    if unmapped:
        out.append("\n## 未映射（生成物有、枚举/段里找不到）\n")
        for f, why in unmapped:
            out.append("- `%s` → %s" % (f, why))
        out.append("")

    os.makedirs(os.path.dirname(args.out), exist_ok=True)
    io.open(args.out, "w", encoding="utf-8").write("\n".join(out))
    print("写出 %s" % args.out)
    print("\n差分前 12:")
    for r in rows[:12]:
        print("  %3d  case %3d  %-38s 采样 gen=%d post=%d  仅生成物常量=%s 算子=%s" % (
            r["score"], r["cid"], r["name"], r["gen_samples"], r["post_samples"],
            ",".join(r["only_gen"][:6]) or "-",
            ",".join("%s%d" % (k, v) for k, v in r["op_only_gen"].items()) or "-"))


if __name__ == "__main__":
    main()

# -*- coding: utf-8 -*-
r"""审计：谱面里出现的每个 filter 名字，能否被 parse_filter_type 解析（纯模拟，不改 C++）。

背景（6.582/6.583）：谱面 `filter` 字段写的是 `Filter` 枚举名（"SuperDot" / "Handheld" / "Weird3D"…），
而 parse_filter_type 多数分支只按 shader 名做子串匹配 ⇒ 整条事件被解析成 FilterType::None 直接丢掉，
表现是「开了跟没开一样」。逐支试太慢，这里一次性把 chart.cpp 的分支表翻成 python 布尔式做全量对账。

等价性：把 `has("X")` 翻成 `("X" in S)`，`!` 翻成 `not`，`&&`/`||` 原样，**保持源码里 if 的先后顺序**
——与 C++ 的子串匹配 + 顺序短路完全一致。跨行 if 或非常规写法会单独报警，不静默跳过。

用法：python tools\filter_parse_audit.py [--charts <目录>]
"""
import glob
import io
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CHART_CPP = os.path.join(ROOT, "src", "systems", "track", "chart.cpp")

lines = io.open(CHART_CPP, encoding="utf-8", errors="replace").read().splitlines()
start = next(i for i, l in enumerate(lines) if "parse_filter_type" in l)
end = next(i for i in range(start + 1, len(lines)) if lines[i].strip() == "}")
body = lines[start:end]

pat = re.compile(r'if\s*\((.+?)\)\s*return\s+FilterType::(\w+)\s*;')
branches = []
warn = []
for ln in body:
    t = ln.strip()
    if not t.startswith("if"):
        continue
    m = pat.search(t)
    if not m:
        if "has(" in t:
            warn.append(t)
        continue
    cond, name = m.group(1), m.group(2)
    py = re.sub(r'has\("([^"]*)"\)', lambda mm: '("%s" in S)' % mm.group(1), cond)
    py = py.replace("&&", " and ").replace("||", " or ")
    py = re.sub(r"!(?=\s*\()", " not ", py)
    # 少量分支用 `s == "LED"` 这种整串相等（不是子串）—— 源码里的形参名是小写 s，翻成大写 S。
    py = re.sub(r"\bs\s*==", "S ==", py)
    branches.append((name, py, t))


eval_fail = []


def parse(s):
    for name, py, _raw in branches:
        try:
            hit = eval(py, {"__builtins__": {}}, {"S": s})
        except Exception as e:
            # C++ 侧不会抛异常；这里只可能是脚本翻译不了该写法 ⇒ 报出来并跳过，不污染后续分支
            if name not in eval_fail:
                eval_fail.append("%s :: %s :: %s" % (name, py, e))
            continue
        if hit:
            return name
    return "None"


charts_dir = os.path.join(ROOT, "charts")
if len(sys.argv) > 2 and sys.argv[1] == "--charts":
    charts_dir = sys.argv[2]

vals = {}
for p in glob.glob(os.path.join(charts_dir, "**", "*.adofai"), recursive=True):
    try:
        j = json.loads(io.open(p, encoding="utf-8-sig", errors="replace").read())
    except Exception:
        continue
    for a in j.get("actions", []):
        if a.get("eventType") in ("SetFilter", "SetFilterAdvanced"):
            v = a.get("filter") or ""
            if v:
                vals.setdefault(v, set()).add(os.path.relpath(p, ROOT))

print("分支 %d 个；跨行/非常规 if 报警 %d 条" % (len(branches), len(warn)))
for w in warn[:12]:
    print("  [!]", w[:130])
print("\n%-40s %-26s %s" % ("filter 值", "解析结果", "出现谱数"))
none_list = []
for v in sorted(vals):
    r = parse(v)
    if r == "None":
        none_list.append(v)
    print("%-40s %-26s %d" % (v, r, len(vals[v])))

print("\n解析成 None 的：%d 个" % len(none_list))
for v in none_list:
    print("  -", v)

if eval_fail:
    print("\n[!] 脚本翻译不了的分支（求值异常，已跳过）：")
    for f in eval_fail:
        print("  ", f)

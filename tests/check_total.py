#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""全量结构门禁（2026-12-27 立）：把「靠人记得」的东西逐条变成断言。

每一条都对应一种**静默失效**——编译器不报、运行不崩、但接手的人会踩空：

  T01 include 路径      #include "x" 指的文件必须真实存在（拆文件/改目录后最常见）
  T02 TU 登记双向       build.ps1 的 $srcs 与磁盘上的 .cpp 必须一一对应（漏登记=没编，多登记=编译报错）
  T03 文件头职责        每个 src 源文件前 3 个非空行里要有注释（第一眼能知道这文件管什么）
  T04 编码与空白卫生    无 BOM、无 TAB、无行尾空白、文件以且仅以一个换行结尾（diff 噪声来源）
  T05 台账编号           docs\\原版对齐台账.md 的 `## 6.xxx` 不得重复，6.6xx 段必须递增
  T06 欠账登记          src 注释里的 TODO/FIXME/HACK 必须进 tests\\total_allow.txt（不许无声挂账）
  T07 shader include 图 每个 filters\\*.hlsl 必须能从某个 shaders\\*.hlsl 传递包含到；每个 include 目标存在
  T08 事件 TU 三向一致   src\\events\\*.cpp 定义的 ev_xxx 必须：① 在 events.h 有声明 ② 被 events 外的代码调用
  T09 systems 目录非空   src\\systems\\* 每个目录都要有被构建覆盖的 .cpp（防空壳目录/孤儿目录）
  T10 门禁总表自洽       docs\\门禁总表.md ↔ tests\\ 下的每个脚本 ↔ dev_check.ps1 的调用，三向不漏
  T11 构建警告棘轮       build\\obj\\*\\log\\*.err.log 里每条 warning 都要在 total_allow.txt 登记（只许减不许增）
  T12 死概念哨兵         已废弃机制（`.horb` 缓存 / chart_cache.cpp / 缓存 magic）不许再出现在文档与注释里
  T13 空 Mods 哨兵       仓库里不许出现 `Mods` 目录；启动游戏的脚本必须钉住工作目录（UMM 按 CWD 找 Mods）
  T14 调试产物哨兵       根目录与受管目录里不许有 PPM/PGM/out.mp4；`--snap` 的默认输出目录不许是 "."

T13 的背景：桌面上那个空 `Mods\` 是 UnityModManager 在**当前工作目录**下建的。只要有一次是「以仓库根为 CWD」启动
ADOFAI（手敲 `Start-Process ...\A Dance of Fire and Ice.exe`、或在仓库根直接 `& .\A Dance...exe`），UMM 就在仓库根
建一个空 `Mods`；它被 `.gitignore` 遮住、且 git 不跟踪空目录，于是谁也不报，就一直躺着。2026-12-15 更早还发生过一次
（`tools\orbitprobe\Mods`，当时是 `Start-Process` 漏了 `-WorkingDirectory` → `0/0 MODS`，OrbitProbe 根本没加载）。
所以这条门禁管两件事：**症状（目录不许存在）** + **病根（启动必须钉 CWD）**。

T12 的背景：`.horb` 缓存 2026-12-19 就整体移除了，但 AGENTS.md 里那条「改 .horb 结构必须升 magic」留到 12-27 还在，
README 还在对外宣称「二进制缓存、二次加载 <100 ms」，于是后来接手的人（含 AI）照着文档讲了一堆不存在的东西。
判别不了「这句话是不是在讲历史」，所以给历史句留一个显式行标记 `DEADTERM-OK`，其余一律红。

用法：
  python tests\\check_total.py            # 严格：任一 FAIL 即 exit 1
  python tests\\check_total.py -v         # 打印每条的实际覆盖数字
  python tests\\check_total.py --list     # 打印参与扫描的文件

白名单 tests\\total_allow.txt：每行 `Txx 相对路径  # 原因`。只用于「历史欠账」，修好就该删行；
T06 的 TODO 也走这个文件（`T06 src\\x.cpp:123  # 原因`）。

判据只做**机械可判定**的事。语义等价、渲染观感、玩法手感不在这里——那些靠 sys_gate / 对拍三档 / 刺激图目检。
"""

import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "src")
TESTS = os.path.join(ROOT, "tests")
SHADERS = os.path.join(SRC, "shaders")
ALLOW = os.path.join(TESTS, "total_allow.txt")
BUILD = os.path.join(ROOT, "build.ps1")
LEDGER = os.path.join(ROOT, "docs", "原版对齐台账.md")
GATE_DOC = os.path.join(ROOT, "docs", "门禁总表.md")
DEV_CHECK = os.path.join(TESTS, "dev_check.ps1")

GEN_DIRS = ("gen", "gen_filters")
CODE_EXT = (".cpp", ".h", ".inl")


def rel(p):
    return os.path.relpath(p, ROOT)


def read(p):
    with open(p, encoding="utf-8", errors="replace") as f:
        return f.read()


def walk_src(exts):
    out = []
    for dp, dns, fns in os.walk(SRC):
        parts = set(dp.split(os.sep))
        if parts & set(GEN_DIRS):
            continue
        for f in fns:
            if f.endswith(tuple(exts)):
                out.append(os.path.join(dp, f))
    return sorted(out)


def load_allow():
    allow = {}
    if not os.path.exists(ALLOW):
        return allow
    for raw in read(ALLOW).splitlines():
        line = raw.split("#", 1)[0].strip()
        if not line:
            continue
        bits = line.split(None, 1)
        if len(bits) == 2:
            allow.setdefault(bits[0], set()).add(bits[1].strip())
            if len(bits) > 2:
                pass
    return allow


def allowed(allow, gid, key):
    return key in allow.get(gid, set())


# ---------------- T01 ----------------
def t01_includes(allow, verbose):
    bad, n = [], 0
    for p in walk_src(CODE_EXT):
        for i, line in enumerate(read(p).splitlines(), 1):
            m = re.match(r'\s*#\s*include\s+"([^"]+)"', line)
            if not m:
                continue
            n += 1
            target = m.group(1).replace("\\", "/")
            cands = [
                os.path.join(SRC, target),
                os.path.join(os.path.dirname(p), target),
                os.path.join(ROOT, target),
            ]
            if any(os.path.exists(c) for c in cands):
                continue
            if allowed(allow, "T01", rel(p)):
                continue
            bad.append(f"{rel(p)}:{i}: #include \"{m.group(1)}\" 找不到（试过 src\\ / 同目录 / 仓库根）")
    return bad, f"引号 include {n} 条，全部可解析"


# ---------------- T02 ----------------
def t02_tus(allow, verbose):
    txt = read(BUILD)
    registered = {}
    for name, p in re.findall(r"^\s*'([A-Za-z0-9_]+)'\s*=\s*'(src\\[^']+\.cpp)'", txt, re.M):
        registered[p.replace("\\", "/")] = name
    has_ev_wild = "'*.cpp'" in txt and "src\\events" in txt
    has_fl_wild = "'*.cpp'" in txt and "src\\filters" in txt
    bad = []
    for p in walk_src((".cpp",)):
        r = rel(p).replace("\\", "/")
        if r.startswith("src/events/") and has_ev_wild:
            continue
        if r.startswith("src/filters/") and has_fl_wild:
            continue
        if r not in registered:
            if not allowed(allow, "T02", r):
                bad.append(f"{r}: 磁盘上有这个 .cpp，但 build.ps1 的 $srcs 没登记（=不会编译）")
    for r in sorted(registered):
        if not os.path.exists(os.path.join(ROOT, r.replace("/", os.sep))):
            bad.append(f"build.ps1 登记的 {r} 不存在（=链接期才炸）")
    seen = {}
    for r, name in registered.items():
        base = os.path.basename(r)
        if base in seen:
            bad.append(f"TU 基名重复：{base}（{seen[base]} / {r}）—— 日志与 obj 会互相覆盖")
        seen[base] = r
    return bad, f"显式登记 {len(registered)} 个 TU + events/filters 通配"


# ---------------- T03 ----------------
def t03_headers(allow, verbose):
    bad = []
    for p in walk_src(CODE_EXT):
        lines = [s for s in read(p).splitlines() if s.strip()]
        head = lines[:3]
        if any(s.lstrip().startswith(("//", "/*", "*")) for s in head):
            continue
        if allowed(allow, "T03", rel(p)):
            continue
        bad.append(f"{rel(p)}: 前 3 个非空行没有注释（第一行就该写清这个文件管什么）")
    return bad, f"{len(walk_src(CODE_EXT))} 个源文件都有文件头注释"


# ---------------- T04 ----------------
def t04_hygiene(allow, verbose):
    bad = []
    files = walk_src(CODE_EXT) + sorted(
        os.path.join(dp, f)
        for dp, _, fns in os.walk(SHADERS)
        for f in fns
        if f.endswith(".hlsl") and not (set(dp.split(os.sep)) & set(GEN_DIRS))
    )
    for p in files:
        r = rel(p)
        raw = open(p, "rb").read()
        if raw.startswith(b"\xef\xbb\xbf"):
            bad.append(f"{r}: 带 UTF-8 BOM")
        text = read(p)
        if "\t" in text:
            first = next(i for i, s in enumerate(text.splitlines(), 1) if "\t" in s)
            bad.append(f"{r}:{first}: 含 TAB（本仓库缩进一律空格）")
        for i, s in enumerate(text.splitlines(), 1):
            if s != s.rstrip():
                bad.append(f"{r}:{i}: 行尾有多余空白")
                break
        # 片上嵌入的 5 个 shaders\*.hlsl 由 embed_shaders.py 逐字符搬进 C 字符串，
        # 它自己就断言「末尾不应有换行」；其余文件统一「以且仅以一个换行结尾」。
        embedded = os.path.normpath(os.path.dirname(p)) == os.path.normpath(SHADERS)
        if embedded:
            if text.endswith(("\n", "\r")):
                bad.append(f"{r}: 末尾多了一个换行（embed_shaders.py 会因此拒绝生成，它按字节搬进 C 字符串）")
        elif not text.endswith("\n"):
            bad.append(f"{r}: 结尾缺换行")
        elif text.endswith("\n\n"):
            bad.append(f"{r}: 结尾有多余空行")
    return bad, f"{len(files)} 个文件无 BOM / 无 TAB / 无行尾空白 / 单尾换行"


# ---------------- T05 ----------------
def t05_ledger(allow, verbose):
    bad = []
    nums = [int(m.group(1)) for m in re.finditer(r"^##\s*6\.(\d{3})", read(LEDGER), re.M)]
    seen = {}
    for n in nums:
        if n in seen:
            bad.append(f"台账编号 6.{n:03d} 重复出现（同一编号两个 `## ` 标题）")
        seen[n] = True
    seq = [n for n in nums if 600 <= n < 700]
    dup = [n for n in seq if seq.count(n) > 1]
    for i in range(1, len(seq)):
        if seq[i] < seq[i - 1] and seq[i] not in dup:
            bad.append(f"台账 6.6xx 段不是递增：6.{seq[i-1]:03d} 之后出现 6.{seq[i]:03d}")
            break
    return bad, f"台账 {len(nums)} 个编号（6.6xx 段 {len(seq)} 个）唯一且递增"


# ---------------- T06 ----------------
def t06_todos(allow, verbose):
    bad, n = [], 0
    pat = re.compile(r"\b(TODO|FIXME|HACK)\b\s*[(:：]")
    for p in walk_src(CODE_EXT + (".hlsl",)):
        r = rel(p)
        for i, line in enumerate(read(p).splitlines(), 1):
            pos = line.find("//")
            if pos < 0:
                continue
            if not pat.search(line[pos:]):
                continue
            n += 1
            key = f"{r}:{i}"
            if allowed(allow, "T06", key) or allowed(allow, "T06", r):
                continue
            bad.append(f"{key}: 注释里有 TODO/FIXME/HACK，但没登记在 tests\\total_allow.txt 的 T06 下")
    return bad, f"注释里的 TODO/FIXME/HACK 共 {n} 处，全部已登记"


# ---------------- T07 ----------------
def t07_shader_graph(allow, verbose):
    bad = []
    inc = re.compile(r'\s*#\s*include\s+"([^"]+)"')
    roots = [os.path.join(SHADERS, f) for f in sorted(os.listdir(SHADERS))
             if f.endswith(".hlsl") and os.path.isfile(os.path.join(SHADERS, f))]
    if not roots:
        return ["src\\shaders 下没有 .hlsl 根文件"], ""
    reach, queue, missing = set(), list(roots), []
    while queue:
        p = queue.pop()
        if p in reach or not os.path.exists(p):
            continue
        reach.add(os.path.normpath(p))
        for line in read(p).splitlines():
            m = inc.match(line)
            if not m:
                continue
            t = os.path.normpath(os.path.join(os.path.dirname(p), m.group(1).replace("\\", "/")))
            if not os.path.exists(t):
                missing.append(f"{rel(p)}: #include \"{m.group(1)}\" 目标不存在")
            else:
                queue.append(t)
    bad += missing
    fl_dir = os.path.join(SRC, "filters")
    for f in sorted(os.listdir(fl_dir)):
        if not f.endswith(".hlsl"):
            continue
        p = os.path.normpath(os.path.join(fl_dir, f))
        r = rel(p)
        if p in reach:
            continue
        if allowed(allow, "T07", r):
            continue
        bad.append(f"{r}: 没有任何 shaders\\*.hlsl 能包含到它（孤儿 GPU 代码）")
    return bad, f"shader include 图 {len(reach)} 个节点，filters\\*.hlsl 全可达"


# ---------------- T08 ----------------
def t08_events(allow, verbose):
    bad = []
    ev_dir = os.path.join(SRC, "events")
    if not os.path.isdir(ev_dir):
        return ["src\\events 不存在"], ""
    # 事件 TU 有两种半边：store_*（读谱落库，声明在 parse_temps.h / deco_temps.h）
    # 与 ev_*（运行侧求值，声明在 events.h）。两边都必须「有声明 + 有外部调用」，否则就是死 TU。
    hdr = "\n".join(read(os.path.join(ev_dir, h))
                    for h in sorted(os.listdir(ev_dir)) if h.endswith(".h"))
    caller_txt = "\n".join(
        read(p) for p in walk_src(CODE_EXT)
        if not rel(p).replace("\\", "/").startswith("src/events/")
    )
    n = 0
    for p in sorted(os.listdir(ev_dir)):
        if not p.endswith(".cpp") or p == "one_shots.cpp":
            continue
        txt = read(os.path.join(ev_dir, p))
        defs = re.findall(r"^(?:void|bool|int32_t|float)\s+((?:ev|store)_[a-z0-9_]+)\s*\(", txt, re.M)
        if not defs:
            bad.append(f"src\\events\\{p}: 找不到 store_* / ev_* 顶层函数定义（不像一个事件 TU）")
            continue
        for d in defs:
            n += 1
            if not re.search(r"\b%s\s*\(" % d, hdr):
                bad.append(f"src\\events\\{p}: {d} 没有在 src\\events\\*.h 里声明")
            if not re.search(r"\b%s\s*\(" % d, caller_txt):
                bad.append(f"src\\events\\{p}: {d} 没有被 events 之外的任何代码调用（死 TU）")
    return bad, f"{n} 个事件处理函数：定义 / events.h 声明 / 外部调用 三向一致"


# ---------------- T09 ----------------
def t09_system_dirs(allow, verbose):
    bad = []
    root = os.path.join(SRC, "systems")
    for d in sorted(os.listdir(root)):
        p = os.path.join(root, d)
        if not os.path.isdir(p):
            continue
        cpps = [os.path.join(dp, f) for dp, _, fns in os.walk(p) for f in fns if f.endswith(".cpp")]
        if not cpps:
            if allowed(allow, "T09", rel(p)):
                continue
            hdrs = [f for _, _, fns in os.walk(p) for f in fns if f.endswith(".h")]
            if hdrs:
                bad.append(f"src\\systems\\{d}\\: 没有 .cpp，只有 {', '.join(hdrs)}"
                           f"（确是 header-only 就登记到 tests\\total_allow.txt 的 T09）")
            else:
                bad.append(f"src\\systems\\{d}\\: 目录里没有任何源文件（空壳/孤儿目录）")
            continue
        r = rel(p).replace("\\", "/")
        if not any(rel(c).replace("\\", "/").startswith(r + "/") for c in cpps):
            bad.append(f"src\\systems\\{d}\\: .cpp 路径不在本目录下")
    dirs = [d for d in sorted(os.listdir(root)) if os.path.isdir(os.path.join(root, d))]
    return bad, f"src\\systems 下 {len(dirs)} 个目录都有 TU"


# ---------------- T10 ----------------
def t10_gate_doc(allow, verbose):
    bad = []
    if not os.path.exists(GATE_DOC):
        return ["docs\\门禁总表.md 不存在（这张表是门禁自己的清单）"], ""
    doc = read(GATE_DOC)
    harness = read(DEV_CHECK) + "\n" + read(os.path.join(TESTS, "run_sys_gates.ps1"))
    scripts = sorted(f for f in os.listdir(TESTS) if f.endswith((".py", ".ps1", ".cpp")))
    for f in scripts:
        if f not in doc:
            bad.append(f"tests\\{f} 没有出现在 docs\\门禁总表.md 里（新门禁没登记=白立）")
    for f in scripts:
        if f == "dev_check.ps1":
            continue
        if f not in harness:
            bad.append(f"tests\\{f} 既没被 dev_check.ps1 / run_sys_gates.ps1 调用，也没在总表里说明为什么不挂")
    for gid, _ in CHECKS:
        if gid.startswith("T") and gid not in doc:
            bad.append(f"门禁总表缺 {gid} 一行")
    return bad, f"总表覆盖 {len(scripts)} 个测试脚本 + T01–T{len(CHECKS):02d}"


# ---------------- T11 ----------------
def t11_warnings(allow, verbose):
    """构建警告棘轮：只许减不许增。

    读 build\\obj\\*\\log\\*.err.log（build.ps1 每个 TU 一份）。日志按预设分目录，取最近一次构建的结果；
    一条 warning 都不许新增 —— 现存 9 条是历史欠账（2026-12-27 基数），登记在 total_allow.txt 的 T11 行。
    """
    bad, n, logs = [], 0, 0
    obj = os.path.join(ROOT, "build", "obj")
    if not os.path.isdir(obj):
        return [], "没找到 build\\obj（还没构建过，跳过）"
    pat = re.compile(r"^(.+?):(\d+):\d+:\s+warning:\s*(.*)$")
    for dp, _, fns in os.walk(obj):
        for f in fns:
            if not (f.endswith(".err.log")):
                continue
            p = os.path.join(dp, f)
            logs += 1
            for line in read(p).splitlines():
                m = pat.match(line.strip())
                if not m:
                    continue
                src = os.path.normpath(os.path.relpath(m.group(1), ROOT))
                if not os.path.exists(os.path.join(ROOT, src)):
                    continue  # 目录搬迁前留下的旧日志（文件都不在了），不算当前构建的警告
                n += 1
                msg = m.group(3)
                fm = re.search(r"\[(-W[\w+-]+)\]", msg)
                # 按「文件 + 警告种类」记账而不是行号：行号会随改注释漂移，种类不会。
                flag = fm.group(1) if fm else "?"
                key = f"{src} [{flag}]"
                if allowed(allow, "T11", key) or allowed(allow, "T11", src):
                    continue
                bad.append(f"{key}: warning「{msg[:70]}」未登记（新警告不许进）")
    return bad, f"{logs} 份编译日志里 {n} 条警告，全部已登记"


# ---------------- T12 ----------------
# (正则, 说明)。只收「已经确认死透、但文档里还在教人用」的机制；不收还在活的东西。
DEAD_TERMS = [
    (r"\.horb", "`.horb` 谱面缓存（2026-12-19 整体移除，磁盘零缓存）"),
    (r"horb_cache", "缓存读写函数（`save/load_horb_cache` 已删）"),
    (r"chart_cache\.cpp", "不存在的 TU（缓存拆分方案 B 已作废）"),
    (r"(缓存\s*magic|magic\s*升|升\s*magic|升\s*HORB)", "谱面缓存 magic 纪律（缓存没了，magic 也就不存在）"),
]
DEAD_MARK = "DEADTERM-OK"   # 行级豁免：写明「这句是历史」的行
DEAD_SCAN_MD = ("AGENTS.md", "HANDOFF.md", "README.md", "README.zh-CN.md")


def t12_dead_terms(allow, verbose):
    """死概念哨兵：已废弃机制不许在现行文档/注释里复活。

    扫描范围：根目录的 4 个对外/协作 md + `docs\\**\\*.md`（除 `docs\\archive\\`）+ `src` 下代码 + `tools\\*.py`。
    `docs\\archive\\` 是历史档案，整目录豁免；台账里的历史段用行标记 `DEADTERM-OK` 豁免。
    """
    pats = [(re.compile(rx), why) for rx, why in DEAD_TERMS]
    targets = [os.path.join(ROOT, f) for f in DEAD_SCAN_MD]
    for dp, dns, fns in os.walk(os.path.join(ROOT, "docs")):
        if os.path.basename(dp) == "archive" or os.sep + "archive" + os.sep in dp + os.sep:
            dns[:] = []
            continue
        targets += [os.path.join(dp, f) for f in fns if f.endswith(".md")]
    targets += walk_src(CODE_EXT)
    targets += [os.path.join(ROOT, "tools", f) for f in os.listdir(os.path.join(ROOT, "tools")) if f.endswith(".py")]
    bad, kept = [], 0
    for p in sorted(set(targets)):
        if not os.path.exists(p):
            continue
        if rel(p) == os.path.join("docs", "目录索引.md"):
            continue  # 脚本生成的索引，内容抄自各文档；手改会被 make_doc_index.py 冲掉
        for i, line in enumerate(read(p).splitlines(), 1):
            if DEAD_MARK in line:
                continue
            for rx, why in pats:
                m = rx.search(line)
                if not m:
                    continue
                key = f"{rel(p)}:{i}"
                if allowed(allow, "T12", key) or allowed(allow, "T12", rel(p)):
                    kept += 1
                    break
                bad.append(f"{key}: 出现「{m.group(0)}」——{why}；历史句请加行标记 {DEAD_MARK}，其余改写")
                break
    return bad, f"扫 {len(set(targets))} 个文件，白名单放行 {kept} 处，其余 0"


# ---------------- T13 ----------------
GAME_EXE_HINT = re.compile(r"A Dance of Fire and Ice\.exe|GAME_EXE", re.I)
SKIP_DIRS_TREE = {".git", "build", "temp", "__pycache__"}


def _walk_files(exts, roots=None):
    out = []
    for base in (roots or [ROOT]):
        for dp, dns, fns in os.walk(base):
            dns[:] = [d for d in dns if d not in SKIP_DIRS_TREE]
            for f in fns:
                if f.endswith(tuple(exts)):
                    out.append(os.path.join(dp, f))
    return sorted(set(out))


def t13_mods(allow, verbose):
    """空 Mods 哨兵：症状（仓库里不许有 Mods 目录）+ 病根（启动游戏必须钉住工作目录）。

    UMM 按当前工作目录解析 `Mods\\`：以仓库根为 CWD 启动一次 ADOFAI，就会在仓库根留下空 `Mods`，
    而且因为被 .gitignore 遮住 + git 不跟踪空目录，永远不会有人报错。见台账 6.670 / 10201 段。
    """
    bad = []
    # (a) 症状：任何名为 Mods 的目录（大小写不敏感）
    for dp, dns, _ in os.walk(ROOT):
        keep = []
        for d in dns:
            if d in SKIP_DIRS_TREE:
                continue
            if d.lower() == "mods":
                bad.append(f"{rel(os.path.join(dp, d))}\\: 出现 Mods 目录 —— 说明有进程以仓库为工作目录启动过 ADOFAI"
                           f"（UMM 按 CWD 建 Mods）；删掉并改用带 -WorkingDirectory 的启动脚本")
                continue
            keep.append(d)
        dns[:] = keep
    # (b) 病根：凡启动游戏的脚本，必须钉住工作目录
    for p in _walk_files((".ps1", ".py")):
        text = read(p)
        if not GAME_EXE_HINT.search(text):
            continue
        r = rel(p)
        if p.endswith(".ps1"):
            if "Start-Process" in text and "-WorkingDirectory" not in text:
                bad.append(f"{r}: 有 Start-Process 启动但没写 -WorkingDirectory（会以调用者的 CWD 启动游戏 → 生成空 Mods）")
        else:
            if "subprocess" in text and "cwd=" not in text:
                bad.append(f"{r}: 用 subprocess 启动但没传 cwd=（同上，CWD 会被继承成仓库根）")
    return bad, "仓库内 0 个 Mods 目录；启动游戏的脚本都钉住了工作目录"


# ---------------- T14 ----------------
# 调试产物：--snap 出 PPM（1280×720 一张 2.7 MB）、--render 出 out.mp4。它们一旦落到受管目录就会进 git 视野。
ARTIFACT_EXT = (".ppm", ".pgm")
ARTIFACT_ROOT_FILES = ("out.mp4",)
ARTIFACT_DIRS = ("src", "tools", "tests", "scripts", "docs")


def t14_artifacts(allow, verbose):
    """调试产物哨兵：根目录与受管目录不许出现 PPM/PGM/out.mp4；`--snap` 默认目录不许是 "."。

    2026-12-27 发现根目录躺着 `snap_0.ppm` / `snap_1.ppm`（各 2.7 MB）：`--snap` 只给谱面、不给输出目录时
    main.cpp 把 out_dir 兜底成 "."，于是产物落在**调用者的当前工作目录**——从仓库根跑一次就堆在根目录。
    已把兜底改成 `temp\\snap`（多级建目录）；这条门禁盯两件事：**已存在的产物** + **兜底不许回退成 "."**。
    """
    bad = []
    for f in sorted(os.listdir(ROOT)):
        p = os.path.join(ROOT, f)
        if os.path.isfile(p) and (f.lower().endswith(ARTIFACT_EXT) or f.lower() in ARTIFACT_ROOT_FILES):
            bad.append(f"{f}: 调试产物落在仓库根（--snap 从根目录跑留下的）；删掉，输出目录请给 temp\\ 下的路径")
    for base in ARTIFACT_DIRS:
        root_dir = os.path.join(ROOT, base)
        if not os.path.isdir(root_dir):
            continue
        for dp, dns, fns in os.walk(root_dir):
            dns[:] = [d for d in dns if d not in SKIP_DIRS_TREE]
            for f in fns:
                if f.lower().endswith(ARTIFACT_EXT) or f.lower() in ARTIFACT_ROOT_FILES:
                    bad.append(f"{rel(os.path.join(dp, f))}: 调试产物不许进受管目录（统一落 temp\\）")
    # 盘符字面量一律不许（产物不许写死输出盘，输入也不许写死私有目录；2026-12-27 清完最后三处）
    for p in walk_src(CODE_EXT):
        for i, line in enumerate(read(p).splitlines(), 1):
            m = re.search(r'"[A-Za-z]:\\\\', line)
            if m:
                bad.append(f"{rel(p)}:{i}: 代码里出现盘符字面量（{line.strip()[:60]}）——"
                           f"输入按 exe 相对路径找、产物落 temp\\")
    # 兜底不许回退：每个离线入口的默认产物都必须落在 temp\ 下
    main_cpp = os.path.join(SRC, "systems", "flow", "main.cpp")
    if os.path.exists(main_cpp):
        fallbacks = [
            ("run_snap(chart_path", '? "."', "--snap 的默认输出目录"),
            ("run_render(chart_path", '"out.mp4"', "--render 的默认输出文件"),
        ]
        for i, line in enumerate(read(main_cpp).splitlines(), 1):
            for call, bad_txt, what in fallbacks:
                if call in line and bad_txt in line:
                    bad.append(f"src\\systems\\flow\\main.cpp:{i}: {what}又回退成 CWD 写法（{bad_txt}），产物会落仓库根")
    return bad, "根目录与受管目录 0 个 PPM/PGM/out.mp4；--snap / --render 默认输出仍在 temp\\"


CHECKS = [
    ("T01", t01_includes),
    ("T02", t02_tus),
    ("T03", t03_headers),
    ("T04", t04_hygiene),
    ("T05", t05_ledger),
    ("T06", t06_todos),
    ("T07", t07_shader_graph),
    ("T08", t08_events),
    ("T09", t09_system_dirs),
    ("T10", t10_gate_doc),
    ("T11", t11_warnings),
    ("T12", t12_dead_terms),
    ("T13", t13_mods),
    ("T14", t14_artifacts),
]


def main():
    verbose = "-v" in sys.argv
    allow = load_allow()
    fails = 0
    for gid, fn in CHECKS:
        try:
            bad, note = fn(allow, verbose)
        except Exception as e:  # 门禁自身崩了也要算失败，不能静默放过
            bad, note = [f"门禁自身异常：{type(e).__name__}: {e}"], ""
        if note and (verbose or not bad):
            print(f"[{gid}] {note}")
        if bad:
            fails += len(bad)
            print(f"[{gid}] FAIL {len(bad)} 处")
            for b in bad[:25]:
                print("   " + b)
            if len(bad) > 25:
                print(f"   ...还有 {len(bad) - 25} 处")
    if fails:
        print(f"\nFAIL: 全量结构门禁 {fails} 处不通过（修代码，不要往 total_allow.txt 里加行）")
        return 1
    print("\nOK: 全量结构门禁通过（T01–T14）")
    return 0


if __name__ == "__main__":
    sys.exit(main())

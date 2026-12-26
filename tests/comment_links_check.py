#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""注释指针闸门（2026-12-24 立）

src 的注释里写了大量"可核对坐标"——台账编号、文档/工具路径、`文件:行号`、`§章节号`。
它们不会因为代码编译而失效，只会因为**文档归档**和**文件拆分**失效，而且失效后没人报错。
本闸门把这些坐标当断言来查，查不到即 FAIL。

  python tests\\comment_links_check.py          # 严格：有断链 exit 1
  python tests\\comment_links_check.py -v       # 额外打印每处"落在 archive 的编号"明细
  python tests\\comment_links_check.py --list   # 打印扫描到的文件

判据（只查能机械判定、不靠语义的）：
  1) 台账编号 6.NNN：必须能在 docs\\原版对齐台账.md 或 docs\\archive\\*.md 里查到
     —— 6.0–6.490 已归档，只要编号真的存在过就算通过（不算断链，只在 -v 里列出来）
  2) 路径：docs\\ tools\\ charts\\ scripts\\ 开头、或 temp\\evidence\\ 开头，必须真实存在；
     temp\\ 下的其它临时产物**不查**（它们本来就不入库）
  3) `文件:行号`：源码类(cpp/h/inl/hlsl)按 src 内同名文件核行数；其余(.cs/.py/.ps1 等)
     按 temp\\evidence 递归同名文件核行数。注释里**明示"旧"**（如 `旧 render.inl:6`）
     视为历史注记，跳过不查
  4) §章节号：必须在 docs\\工程记忆.md 里有对应标题；只存在于归档的，注释必须显式写
     `归档 §NN` / `archive §NN`，否则读者会照原路径找空

白名单 tests\\comment_links_allow.txt：历史欠账，**只许减不许增**（格式见该文件）
"""

import os
import re
import sys
import glob

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "src")
LEDGER = os.path.join(ROOT, "docs", "原版对齐台账.md")
MEMORY = os.path.join(ROOT, "docs", "工程记忆.md")
ARCHIVE = os.path.join(ROOT, "docs", "archive")
ALLOW = os.path.join(ROOT, "tests", "comment_links_allow.txt")

SRC_EXT = (".cpp", ".h", ".inl", ".hlsl")
CODE_EXT = SRC_EXT + (".cs", ".py", ".ps1", ".txt", ".json", ".tsv")


def strip_comments(path):
    """[(起始行号, 注释正文)]，含 // 与 /* */。不处理字符串字面量里的 //（本仓库注释里没有该情况）"""
    out = []
    try:
        lines = open(path, encoding="utf-8", errors="replace").read().splitlines()
    except OSError:
        return out
    in_block, start, buf = False, 0, []
    for i, s in enumerate(lines, 1):
        if in_block:
            j = s.find("*/")
            if j < 0:
                buf.append(s)
                continue
            buf.append(s[:j])
            in_block = False
            out.append((start, "\n".join(buf)))
            buf = []
            s = s[j + 2:]
        while True:
            k = s.find("/*")
            p = s.find("//")
            if k < 0:
                if p >= 0:
                    out.append((i, s[p:]))
                break
            if 0 <= p < k:
                out.append((i, s[p:]))
                break
            rest = s[k + 2:]
            e = rest.find("*/")
            if e >= 0:
                out.append((i, rest[:e]))
                s = rest[e + 2:]
            else:
                in_block, start, buf = True, i, [rest]
                break
    return out


def collect():
    files = []
    for dp, _, fns in os.walk(SRC):
        if os.sep + "gen" in dp:
            continue
        for f in fns:
            if f.endswith(SRC_EXT):
                files.append(os.path.join(dp, f))
    return sorted(files)


def main():
    verbose = "-v" in sys.argv
    list_files = "--list" in sys.argv

    files = collect()
    if not files:
        print(f"FAIL: {SRC} 下没扫到源文件")
        return 1

    ledger_txt = open(LEDGER, encoding="utf-8", errors="replace").read()
    ledger_nums = {int(x) for x in re.findall(r"(?<![\d.])6\.(\d{3})(?![\d])", ledger_txt)}
    arch_nums = set()
    for p in glob.glob(os.path.join(ARCHIVE, "*.md")):
        arch_nums |= {int(x) for x in re.findall(r"(?<![\d.])6\.(\d{3})(?![\d])",
                                                 open(p, encoding="utf-8", errors="replace").read())}

    mem_txt = open(MEMORY, encoding="utf-8", errors="replace").read()
    mem_secs = {int(a or b) for a, b in
                re.findall(r"^#+\s*§?\s*(\d+)[\.、 ]|^#+\s*§\s*(\d+)", mem_txt, re.M)}
    arch_txt = ""
    for p in glob.glob(os.path.join(ARCHIVE, "*.md")):
        arch_txt += open(p, encoding="utf-8", errors="replace").read()

    # 行数索引
    src_lines = {}
    for p in files:
        src_lines.setdefault(os.path.basename(p), []).append(p)
    ev_lines = {}
    ev_root = os.path.join(ROOT, "temp", "evidence")
    for dp, _, fns in os.walk(ev_root):
        for f in fns:
            if f.endswith(CODE_EXT):
                p = os.path.join(dp, f)
                ev_lines.setdefault(f, []).append(p)
    ev_basenames = set(ev_lines)
    # temp\ 下任何现存转储（audit\ 等）也算可核对；被清理掉的自然查不到 -> 走后白名单
    for dp, _, fns in os.walk(os.path.join(ROOT, "temp")):
        for f in fns:
            if f.endswith(CODE_EXT):
                p = os.path.join(dp, f)
                if p not in ev_lines.setdefault(f, []):
                    ev_lines[f].append(p)

    def nlines(p):
        return sum(1 for _ in open(p, encoding="utf-8", errors="replace"))

    RE_REF = re.compile(r"([A-Za-z_][\w.]*\.(?:cs|hlsl|h|inl|cpp|py|ps1|txt))[:：](\d+)(?:\s*[-–~]\s*(\d+))?")
    RE_PATH = re.compile(r"((?:docs|tools|tests|charts|scripts|temp)\\[^\s`）)，,、;；|]+?\.(?:md|ps1|py|cs|adofai|txt|json|tsv))")
    RE_NUM = re.compile(r"(?<![\d.])6\.(\d{3})(?![\d])")
    RE_SEC = re.compile(r"(归档|archive)?\s*§\s*(\d+)")

    fails = []          # (relpath, line, kind, token, why)
    archive_only = []   # 编号只在归档里命中

    for p in files:
        rel = os.path.relpath(p, ROOT)
        for ln, text in strip_comments(p):
            for m in RE_NUM.finditer(text):
                n = int(m.group(1))
                if n in ledger_nums:
                    continue
                if n in arch_nums:
                    archive_only.append((rel, ln, f"6.{n:03d}"))
                    continue
                fails.append((rel, ln, "ledger", f"6.{n:03d}", "活台账和 archive 里都没有这个编号"))
            for m in RE_PATH.finditer(text):
                q = m.group(1).strip()
                if os.path.exists(os.path.join(ROOT, q)):
                    continue
                if q.lower().startswith("temp\\"):
                    # temp\ 是临时工作区：真值证据必须落在 temp\evidence\ 下。
                    # 若同名文件只在 temp\evidence\ 里存在，说明注释把"evidence\\"这一层写丢了。
                    base = os.path.basename(q)
                    if base in ev_basenames:
                        fails.append((rel, ln, "path", q,
                                      "少了 evidence\\ 一层（同名文件在 temp\\evidence\\ " + base + "）"))
                    # 其余 temp\ 临时产物（会被清理）不判失败
                    continue
                fails.append((rel, ln, "path", q, "路径不存在"))
            for m in RE_REF.finditer(text):
                name, a, b = m.group(1), int(m.group(2)), m.group(3)
                hi = max(a, int(b)) if b else a
                # 明示"旧"的历史注记跳过：往前看 12 个字符有没有"旧"
                head = text[max(0, m.start() - 12):m.start()]
                if "旧" in head:
                    continue
                base = os.path.basename(name)
                pool = src_lines.get(base) if name.endswith(SRC_EXT) else None
                pool = pool or ev_lines.get(base)
                if not pool:
                    fails.append((rel, ln, "ref", m.group(0), "引用的文件找不到"))
                    continue
                best = max(nlines(q) for q in pool)
                if hi > best:
                    fails.append((rel, ln, "ref", m.group(0), f"{base} 只有 {best} 行"))
            for m in RE_SEC.finditer(text):
                marker, n = m.group(1), int(m.group(2))
                if n in mem_secs:
                    continue
                in_arch = re.search(r"^#+\s*(?:§\s*)?%d[\.、 ]" % n, arch_txt, re.M)
                if marker and in_arch:
                    continue                      # 显式写了"归档 §NN"，读者能找到
                if not in_arch:
                    fails.append((rel, ln, "sec", f"§{n}", "工程记忆和归档里都没有这一节"))
                else:
                    fails.append((rel, ln, "sec", f"§{n}",
                                  "该节已归档，注释要写成「归档 §%d」否则读者照 docs\\工程记忆.md 找不到" % n))

    allow = set()
    if os.path.exists(ALLOW):
        for line in open(ALLOW, encoding="utf-8", errors="replace"):
            line = line.strip()
            if line and not line.startswith("#"):
                allow.add(line)
    stale = {a for a in allow if not any(a == f"{k}:{t}" for _, _, k, t, _ in fails)}

    print(f"扫描文件: {len(files)} 个（src 递归 cpp/h/inl/hlsl，排除 gen\\）")
    print(f"台账编号池: 活台账 {len(ledger_nums)} 个 + archive 独有 {len(arch_nums - ledger_nums)} 个")
    print(f"§章节池: 工程记忆 {len(mem_secs)} 个标题")
    if list_files:
        for p in files:
            print("  扫: " + os.path.relpath(p, ROOT))
    if verbose:
        print(f"\n落在 archive 的台账编号引用: {len(archive_only)} 处（不算断链，仅提示）")
        for r in archive_only[:60]:
            print("   ", " | ".join(map(str, r)))
    if stale:
        print(f"\n提示: 白名单里有 {len(stale)} 条已经不需要了（对应断链已修好），可以删掉：")
        for s in sorted(stale):
            print("  - " + s)

    real = [f for f in fails if f"{f[2]}:{f[3]}" not in allow]
    if real:
        print(f"\nFAIL: {len(real)} 处注释指针断链")
        for rel, ln, kind, tok, why in real[:80]:
            print(f"   {rel}:{ln}  [{kind}] {tok}  — {why}")
        if len(real) > 80:
            print(f"   ...还有 {len(real) - 80} 处")
        print("\n修法：能改坐标就改坐标；确实追不到的历史注记，写进 tools\\comment_links_allow.txt（只许减不许增）")
        return 1

    print(f"\nOK: 注释指针全部可落地（白名单放行 {len(fails) - len(real)} 处）")
    return 0


if __name__ == "__main__":
    sys.exit(main())

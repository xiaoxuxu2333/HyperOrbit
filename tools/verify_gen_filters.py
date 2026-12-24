#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""tools\\verify_gen_filters.py —— 把 src\\shaders\\gen_filters\\*.hlsl 逐个用 fxc 编译一遍。

生成物的价值不在"看起来像 HLSL"，而在"能过编译"。按文件里记的 profile 分两路：
  - **vs_4_0**（导出文件自带 VSIn/VSOut + SV_POSITION）→ 直接 `fxc /T vs_4_0 /E FX_xxx` 编原文件。
  - **ps_4_0** → 套一个最小 PS 入口：`#include` 之后按签名补 v 参数与 cb 数组（局部零初始化）。
它只写 temp\\gen_filter_check\\，不碰 src。
"""

import glob
import os
import re
import subprocess

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GEN = os.path.join(ROOT, "src", "shaders", "gen_filters")
TMP = os.path.join(ROOT, "temp", "gen_filter_check")

FXC_CANDIDATES = glob.glob(r"C:\Program Files (x86)\Windows Kits\10\bin\*\x64\fxc.exe")


def find_fxc():
    xs = sorted(FXC_CANDIDATES)
    return xs[-1] if xs else None


def parse_sig(txt):
    """返回 (入口名, profile, [v 参数个数], [(cb号, 行数)])。"""
    m = re.search(r"(?:float4|VSOut)\s+(FX_\w+)\(([^)]*)\)\s*\{", txt)
    if not m:
        return None, None, 0, []
    name, argtxt = m.group(1), m.group(2)
    nv = len(re.findall(r"\bfloat4 v\d+\b", argtxt))
    cbs = [(int(a), int(b)) for a, b in re.findall(r"float4 cb(\d+)\[(\d+)\]", argtxt)]
    p = re.search(r"\b(ps_\d_\d|vs_\d_\d)\b", txt.split("\n")[0])
    return name, (p.group(1) if p else "ps_4_0"), nv, cbs


def build_wrapper(path, name, nv):
    """ps 入口：常量缓冲已是文件里的 cbuffer，只有 vN 需要按参数传。"""
    head = '#include "%s"\n' % path.replace("\\", "/")
    args = ["uv"] * max(1, nv)
    body = (
        "float4 PSMain(float4 pos : SV_POSITION, float4 uv : TEXCOORD0) : SV_Target {\n"
        "    return %s(%s);\n}\n" % (name, ", ".join(args)))
    return head + body


def main():
    fxc = find_fxc()
    if not fxc:
        print("找不到 fxc.exe（Windows SDK 10 未安装？）")
        return 2
    files = sorted(glob.glob(os.path.join(GEN, "*.hlsl")))
    if not files:
        print("没有导出文件：%s" % GEN)
        return 2
    os.makedirs(TMP, exist_ok=True)

    ok, bad = 0, []
    nvs = 0
    for p in files:
        txt = open(p, encoding="utf-8", errors="replace").read()
        name, prof, nv, cbs = parse_sig(txt)
        if not name:
            bad.append((os.path.basename(p), "解析签名失败"))
            continue
        if prof.startswith("vs_"):
            nvs += 1
            entry, target = name, prof
            cmd = [fxc, "/nologo", "/T", target, "/E", entry, "/O0", p]
        else:
            wp = os.path.join(TMP, os.path.splitext(os.path.basename(p))[0] + "_main.hlsl")
            open(wp, "w", encoding="utf-8", newline="\n").write(
                build_wrapper(p, name, nv))
            cmd = [fxc, "/nologo", "/T", "ps_4_0", "/E", "PSMain", "/O0", wp]

        # fxc 的 local 参数上限：ps 8 个 / vs 8 个十六字节槽，超了就先记下来
        r = subprocess.run(cmd, capture_output=True, text=True, errors="replace")
        out = (r.stdout or "") + (r.stderr or "")
        if r.returncode == 0:
            ok += 1
        else:
            first = [l for l in out.splitlines() if "error" in l.lower()]
            bad.append((os.path.basename(p), first[0].strip() if first else out.strip()[:120]))

    print("fxc: %s" % fxc)
    print("导出文件 %d 个（其中 vs %d / ps %d）：编译通过 %d，失败 %d"
          % (len(files), nvs, len(files) - nvs, ok, len(bad)))
    if bad:
        print("\n失败明细：")
        for f, why in bad:
            print("  %-42s %s" % (f, why[:150]))
    return 0 if not bad else 1


if __name__ == "__main__":
    main()

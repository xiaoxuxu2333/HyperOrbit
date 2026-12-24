#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""生成消融谱面（不动原谱，只新增文件）。

为什么用「消融谱」而不是 mod 里按名字关渲染器：关渲染器是按对象/层猜，装饰有 250 个、
分布在 Bg/Default 两层，还会在运行中被 MoveDecorations 重新激活；而消融谱是在数据层直接
把事件删掉，原版引擎自己渲染出来的就是那一档的真值，不存在「没关干净」。

三个变体（沿用 charts\\메인 里 SUPERMIX 那套命名）：
  <原名> - nodeco.adofai   删装饰事件（AddDecoration/AddText/AddObject/MoveDecorations…）
  <原名> - nofx.adofai     删屏幕效果事件（Flash/Bloom/ShakeScreen/SetFilter/SetVignette…）
  <原名> - core.adofai     两者都删 —— 只剩轨道 + 相机

用法：
  python tools\\make_ablation_charts.py "<level.adofai 路径>"
"""
import json
import os
import re
import sys
import collections

DECO_EVENTS = {
    "AddDecoration", "AddText", "AddObject", "MoveDecorations",
    "SetDefaultText", "SetText", "SetObject", "SetDecorationFilter",
    "EmitParticles", "AddParticle", "ClearDecorations", "SetParticle",
}
FX_EVENTS = {
    "Flash", "Bloom", "ShakeScreen", "SetFilter", "SetVignette",
    "MoveScreen", "SetScreenScroll", "ScreenScroll", "ScreenTile",
}

NESTED_KEYS = ("repeatEvents", "events")


def load_tolerant(text):
    """ADOFAI 谱面可能带 // 注释和尾逗号，标准 json 会直接失败。"""
    try:
        return json.loads(text)
    except Exception:
        pass
    out, i, n, instr, esc = [], 0, len(text), False, False
    while i < n:
        c = text[i]
        if instr:
            out.append(c)
            if esc:
                esc = False
            elif c == "\\":
                esc = True
            elif c == '"':
                instr = False
            i += 1
            continue
        if c == '"':
            instr = True
            out.append(c)
            i += 1
            continue
        if c == "/" and i + 1 < n and text[i + 1] == "/":
            while i < n and text[i] not in "\r\n":
                i += 1
            continue
        out.append(c)
        i += 1
    t = re.sub(r",(\s*[}\]])", r"\1", "".join(out))
    return json.loads(t)


def filter_actions(actions, drop):
    kept, removed = [], collections.Counter()
    for a in actions:
        et = a.get("eventType")
        if et in drop:
            removed[et] += 1
            continue
        for k in NESTED_KEYS:
            if isinstance(a.get(k), list):
                a[k], sub = filter_actions(a[k], drop)
                removed.update(sub)
        kept.append(a)
    return kept, removed


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    src = os.path.abspath(sys.argv[1])
    if not os.path.isfile(src):
        print("谱面不存在:", src)
        return 2
    data = load_tolerant(open(src, encoding="utf-8-sig").read())
    acts = data.get("actions", [])
    before = len(acts)
    print("源谱:", src)
    print("tiles =", len(data.get("pathData", "")), " actions =", before)

    base, ext = os.path.splitext(src)
    variants = [
        ("nodeco", DECO_EVENTS),
        ("nofx", FX_EVENTS),
        ("core", DECO_EVENTS | FX_EVENTS),
    ]
    for tag, drop in variants:
        d2 = json.loads(json.dumps(data))  # 深拷贝，避免三份互相污染
        d2["actions"], removed = filter_actions(d2["actions"], drop)
        # 静态装饰不在 actions 里，而是顶层 decorations 数组；nodeco/core 必须一起清掉，
        # 否则「删了 228 条 MoveDecorations 但装饰还在原处」——这正是上一轮画面里还剩装饰的原因。
        ndeco = 0
        if tag in ("nodeco", "core"):
            for key in ("decorations", "decorationsV2"):
                if isinstance(d2.get(key), list):
                    ndeco += len(d2[key])
                    d2[key] = []
        out = f"{base} - {tag}{ext}"
        with open(out, "w", encoding="utf-8", newline="\n") as f:
            json.dump(d2, f, ensure_ascii=False, separators=(",", ":"))
        print(f"  {tag:7s} actions {before} -> {len(d2['actions'])}  删事件 {sum(removed.values()):4d}  "
              f"删静态装饰 {ndeco:4d}  ({', '.join(f'{k}×{v}' for k, v in removed.most_common(5)) or '-'})")
        print("        ->", out)
    return 0


if __name__ == "__main__":
    sys.exit(main())

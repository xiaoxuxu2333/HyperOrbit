# -*- coding: utf-8 -*-
"""把 charts/filters/one/*.adofai 统一命名为「完整滤镜组件名」。

权威来源：
  * SetFilter        -> src/filter_order.h 的 kLegacyMap（谱面枚举名 -> 组件类名）
  * SetFilterAdvanced-> 事件里的 filter 字段本身（组件名）
`/` 换成 `__` 以区分 `CameraFilterPack/EXTRA_Rotation` 与 `CameraFilterPack_EXTRA_Rotation`
这类真·不同组件；`backup.adofai` 是原版关卡编辑器自动产物，不纳入。

同一组件有多份探针谱时追加 `__<原文件名>` 保语义；原文件名本身等于组件名的用 `__std`。

用法：
  python tools/rename_filter_charts.py            # dry-run
  python tools/rename_filter_charts.py --apply    # 执行 + 写 docs/滤镜单谱清单.md
"""
import io, json, glob, os, re, sys, collections

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ONE = os.path.join(ROOT, "charts", "filters", "one")
ORDER = os.path.join(ROOT, "src", "filter_order.h")
MAPDOC = os.path.join(ROOT, "docs", "滤镜单谱清单.md")
SKIP = {"backup"}


def legacy_map():
    txt = io.open(ORDER, encoding="utf-8").read()
    blk = txt[txt.index("kLegacyMap"):]
    blk = blk[: blk.index("};")]
    return {m.group(1): m.group(2)
            for m in re.finditer(r'\{"([^"]+)",\s*"([^"]+)"\}', blk)}


def comp_of(chart, lmap, unknown):
    d = json.load(io.open(chart, encoding="utf-8-sig"))
    comps = []
    for ev in d.get("actions", []):
        et = ev.get("eventType", "")
        v = ev.get("filter")
        if not v:
            continue
        if et == "SetFilter":
            if v in lmap:
                comps.append(lmap[v])
            else:
                # 有的探针谱走 SetFilter 但 filter 写成组件名；只有真不认识的才记下来
                if not str(v).startswith("CameraFilterPack") and not str(v).startswith(("PolarScreen", "ScreenTile", "CameraMotionBlur", "FallingPetals")):
                    unknown[v] = unknown.get(v, 0) + 1
                comps.append(str(v))
        elif et == "SetFilterAdvanced":
            comps.append(str(v).replace("/", "__"))
    return sorted(set(comps))


def sanitize(name):
    s = re.sub(r"[^A-Za-z0-9_]+", "_", name)
    return re.sub(r"_+", "_", s).strip("_")


def plan():
    lmap = legacy_map()
    unknown = {}
    rows = []
    for f in sorted(glob.glob(os.path.join(ONE, "*.adofai"))):
        base = os.path.splitext(os.path.basename(f))[0]
        if base in SKIP:
            continue
        rows.append((f, base, comp_of(f, lmap, unknown)))
    by = collections.defaultdict(list)
    multi = []
    for f, base, comps in rows:
        if len(comps) == 1:
            by[comps[0]].append((f, base))
        elif len(comps) == 0:
            # 谱里一个 filter 事件都没有 = 纯"关闭"基线谱，用 NoFilter__ 前缀保留原语义
            by["NoFilter__" + sanitize(base)].append((f, base))
        else:
            # 一个谱里挂了多个不同滤镜（组合探针）：用 + 连接组件名，避免和"多份"的 __ 混淆
            multi.append((base, comps))
            by["+".join(comps)].append((f, base))
    out = []
    for comp, group in by.items():
        if len(group) == 1:
            out.append((group[0][0], group[0][1], comp + ".adofai"))
        else:
            for f, base in group:
                suffix = sanitize(base)
                if suffix.lower() == sanitize(comp).lower():
                    suffix = "std"
                out.append((f, base, "%s__%s.adofai" % (comp, suffix)))
    seen, final = {}, []
    for f, base, new in out:
        if new in seen:
            seen[new] += 1
            new = "%s__%d.adofai" % (new[:-len(".adofai")], seen[new])
        else:
            seen[new] = 1
        final.append((f, base, new))
    return final, unknown, multi


if __name__ == "__main__":
    final, unknown, multi = plan()
    names = [n for _, _, n in final]
    print("参评谱 %d ；目标名唯一 %d" % (len(final), len(set(names))))
    pref = collections.Counter(n.split("__")[0] for n in names)
    print("组件数 %d ；多份组件 %d（%d 个文件）"
          % (len(pref), sum(1 for v in pref.values() if v > 1),
             sum(v for v in pref.values() if v > 1)))
    if unknown:
        print("!! kLegacyMap 查不到的 SetFilter 值:", unknown)
    if multi:
        print("!! 一个谱里出现多个不同滤镜:", multi)
    changed = [(b, n) for _, b, n in final if b + ".adofai" != n]
    print("需改名 %d" % len(changed))
    for b, n in changed[:18]:
        print("  %-46s -> %s" % (b, n))
    if "--apply" in sys.argv:
        for f, base, new in final:
            dst = os.path.join(ONE, new)
            if os.path.abspath(f) == os.path.abspath(dst):
                continue
            if base.lower() == os.path.splitext(new)[0].lower():
                if base == os.path.splitext(new)[0]:
                    continue
                # Windows 大小写不敏感：同 inode 只变大小写，走两步改名
                tmp = os.path.join(ONE, base + ".__tmp__")
                os.rename(f, tmp)
                os.rename(tmp, dst)
                continue
            if os.path.exists(dst):
                raise RuntimeError("目标已存在: " + new)
            os.rename(f, dst)
        lines = ["# 单滤镜谱清单（名 = 完整滤镜组件名）", "",
                 "生成器 `tools\\rename_filter_charts.py`；改名依据 `src\\filter_order.h` 的 `kLegacyMap`",
                 "（SetFilter 枚举名 → 组件类名）+ SetFilterAdvanced 的 `filter` 字段。",
                 "同一组件多份探针谱用 `__<原名>` 区分，标准探针为 `__std`；`backup.adofai` 不纳入。", "",
                 "| 组件名 | 谱文件 | 原文件名 |", "| --- | --- | --- |"]
        for f, base, new in sorted(final, key=lambda x: x[2].lower()):
            lines.append("| %s | `%s` | `%s.adofai` |" % (new.split("__")[0].replace(".adofai", ""), new, base))
        io.open(MAPDOC, "w", encoding="utf-8", newline="").write("\n".join(lines) + "\n")
        print("已改名，写出 docs/滤镜单谱清单.md")

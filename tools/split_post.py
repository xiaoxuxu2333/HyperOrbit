# -*- coding: utf-8 -*-
"""把 post.hlsl 里的滤镜代码块搬到 src/filters/<Name>.hlsl，原位留 #include。

字节等价原则（关键约束，勿改）：
  * 子文件内容 = 原代码块逐行原样（含原始缩进），**不许加任何额外行**；
  * 原 #include 行整行替换，展开后与拆分前逐字节相同
    => fxc 编译产物、运行时 raw string 均不变，像素零差异。
  * 说明性注释（"// 6.xxx：CameraFilterPack_..."）留在 post.hlsl 原位置，
    因此在 post.hlsl 里仍能读到每支的来龙去脉，子文件只放代码。

用法：
  python tools/split_post.py '[[name, 行号], ...]'            # dry-run
  python tools/split_post.py '[[name, 行号], ...]' --apply    # 执行
"""
import io, os, sys, json

POST = r"src\shaders\post.hlsl"
OUTDIR = r"src\filters"
INC_PREFIX = "../filters/"


def find_block_end(lines, start):
    depth, seen = 0, False
    for k in range(start, len(lines)):
        for ch in lines[k]:
            if ch == "{":
                depth += 1
                seen = True
            elif ch == "}":
                depth -= 1
        if seen and depth == 0:
            return k
    raise RuntimeError("块未闭合: L%d" % (start + 1))


def plan(specs):
    lines = io.open(POST, encoding="utf-8").read().split("\n")
    items = []
    for name, ln in specs:
        s = ln - 1
        if not lines[s].lstrip().startswith(("if", "{")):
            k = s
            while k < len(lines) and not lines[k].lstrip().startswith(("if", "{")):
                k += 1
            s = k
        e = find_block_end(lines, s)
        items.append(dict(name=name, start=s, end=e,
                          start_line=s + 1, end_line=e + 1, nlines=e - s + 1))
    return lines, items


if __name__ == "__main__":
    arg = sys.argv[1]
    specs = json.loads(io.open(arg, encoding="utf-8").read() if arg.endswith(".json") else arg)
    lines, items = plan(specs)
    for it in items:
        print("{name:22s} L{start_line}-L{end_line} ({nlines} 行) | {first}".format(
            first=lines[it["start"]].strip()[:52], **it))
    if "--apply" in sys.argv:
        for it in sorted(items, key=lambda x: -x["start"]):
            body = lines[it["start"]:it["end"] + 1]
            pad = len(lines[it["start"]]) - len(lines[it["start"]].lstrip())
            io.open(os.path.join(OUTDIR, it["name"] + ".hlsl"), "w",
                    encoding="utf-8", newline="").write("\n".join(body))
            lines[it["start"]:it["end"] + 1] = [
                " " * pad + '#include "%s%s.hlsl"   // 正文见 src/filters/%s.hlsl'
                % (INC_PREFIX, it["name"], it["name"])]
        io.open(POST, "w", encoding="utf-8", newline="").write("\n".join(lines))
        print("已写出 %d 个 hlsl 并原位替换为 #include" % len(items))

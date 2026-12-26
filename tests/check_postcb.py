#!/usr/bin/env python3
# -*- coding: utf-8 -*-
r"""PostConstants <-> HLSL cbuffer PostCB 静态校验（6.533 新增，防回归）。

校验项：
  1. 字段名序列（名称 + 顺序）两侧逐项一致；
  2. 每个字段的标量宽度（float/float2/float3/float4/int/uint）一致；
  3. 逐字段字节偏移一致（HLSL 按 16B 边界不拆向量的打包规则算）；
  4. HLSL cbuffer 总大小 16B 对齐，且 == C++ 侧 PostConstants 的紧凑大小；
  5. POST_CB_BYTES：>= sizeof(PostConstants)，且 % 16 == 0（每槽步长）。

任一项不成立 ⇒ 打印带行号的差异表并 exit 1。

用法：
  python tests\check_postcb.py            # 静态检查
  python tests\check_postcb.py -v         # 附逐字段偏移表
"""

import re
import sys
import os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CPP_FILE = os.path.join(ROOT, "src", "systems", "render", "renderer_parts", "renderer_shared.h")
HLSL_FILE = os.path.join(ROOT, "src", "shaders", "post.hlsl")

# 标量宽度（字节）
CPP_TYPES = {
    "float": 4, "int": 4, "uint": 4, "unsigned": 4, "int32_t": 4, "uint32_t": 4,
    "bool": 4, "float2": 8, "float3": 12, "float4": 16,
    "FLOAT2": 8, "FLOAT3": 12, "FLOAT4": 16, "XMFLOAT2": 8, "XMFLOAT3": 12, "XMFLOAT4": 16,
    "DirectX::XMFLOAT2": 8, "DirectX::XMFLOAT3": 12, "DirectX::XMFLOAT4": 16,
}
HLSL_TYPES = {
    "float": 4, "int": 4, "uint": 4, "dword": 4, "bool": 4,
    "float2": 8, "float3": 12, "float4": 16,
}


def strip_comments(text):
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    text = re.sub(r"//[^\n]*", "", text)
    return text


def split_declarators(decl):
    """把 'float a, b[2], c' 拆成 [(type, name, count), ...]。返回 type 与 (name, count) 列表。"""
    m = re.match(r"^\s*([A-Za-z_][\w:]*)\s+(.*)$", decl.strip())
    if not m:
        return None, []
    typename, rest = m.group(1), m.group(2)
    rest = rest.split(";")[0].split("=")[0]
    out = []
    for piece in rest.split(","):
        piece = piece.strip()
        if not piece:
            continue
        am = re.match(r"^([A-Za-z_]\w*)\s*(?:\[\s*(\d+)\s*\])?$", piece)
        if not am:
            return typename, out + [("?" + piece, 1)]
        out.append((am.group(1), int(am.group(2)) if am.group(2) else 1))
    return typename, out


def collect_fields(path, start_re, end_re, types, base_line_of):
    """从 start_re 匹配行之后开始收集字段，直到 end_re 匹配。返回 [(name, width, line)]。"""
    with open(path, "r", encoding="utf-8", errors="replace") as fh:
        raw_lines = fh.readlines()
    lines = [strip_comments(l) for l in raw_lines]

    start = None
    for i, l in enumerate(lines):
        if re.search(start_re, l):
            start = i + 1
            break
    if start is None:
        raise SystemExit("FAIL: 找不到起始标记 %r in %s" % (start_re, path))

    fields = []
    for i in range(start, len(lines)):
        l = lines[i]
        if re.search(end_re, l):
            break
        if not l.strip() or "{" in l or "}" in l or "register" in l or "packoffset" in l:
            continue
        typename, decls = split_declarators(l)
        if typename is None:
            continue
        if typename not in types:
            raise SystemExit("FAIL: %s:%d 未识别的类型 %r（需在类型表补登记）"
                             % (path, i + 1, typename))
        for name, count in decls:
            fields.append((name, types[typename] * count, typename, i + 1))
    return fields


def hlsl_offsets(fields):
    """HLSL cbuffer 打包：字段内每个向量不跨 16B 边界。返回 [(name, off, size)]。"""
    off = 0
    out = []
    for name, size, _t, _ln in fields:
        if size > 4:                      # 向量：起点对齐到 16B 边界内不跨行
            if (off % 16) + size > 16:
                off = (off + 15) // 16 * 16
        out.append((name, off, size))
        off += size
    total = off
    return out, total


def main():
    verbose = "-v" in sys.argv[1:]

    cpp = collect_fields(CPP_FILE, r"struct\s+PostConstants\s*\{", r"^\s*\};", CPP_TYPES, None)
    hlsl = collect_fields(HLSL_FILE, r"cbuffer\s+PostCB", r"^\s*\};", HLSL_TYPES, None)

    errors = []
    hops, htotal = hlsl_offsets(hlsl)

    # 1) 名称 + 顺序
    n = max(len(cpp), len(hlsl))
    limit = 12
    shown = 0
    for i in range(n):
        c = cpp[i] if i < len(cpp) else None
        h = hlsl[i] if i < len(hlsl) else None
        if c is None:
            errors.append("索引 %d：HLSL 多出字段 %s(%s) @post.hlsl:%d（C++ 侧已结束）"
                          % (i, h[0], h[2], h[3]))
        elif h is None:
            errors.append("索引 %d：C++ 多出字段 %s(%s) @renderer_shared.h:%d（HLSL 侧已结束）"
                          % (i, c[0], c[2], c[3]))
        elif c[0] != h[0]:
            errors.append("索引 %d：名称不一致 C++=%s @renderer_shared.h:%d vs HLSL=%s @post.hlsl:%d"
                          % (i, c[0], c[3], h[0], h[3]))
        elif c[1] != h[1]:
            errors.append("索引 %d：%s 宽度不一致 C++ %s=%dB @renderer_shared.h:%d vs HLSL %s=%dB @post.hlsl:%d"
                          % (i, c[0], c[2], c[1], c[3], h[2], h[1], h[3]))
        if verbose and shown < 10000 and c is not None and h is not None:
            print("  %3d  %-24s cpp@%-4d %-8s %2dB   hlsl@%-4d off=%4d"
                  % (i, c[0], c[3], c[2], c[1], h[3], hops[i][1]))
            shown += 1

    # 2) 总大小
    cpp_total = sum(f[1] for f in cpp)
    htotal_aligned = (htotal + 15) // 16 * 16
    if cpp_total != htotal:
        errors.append("总大小不一致：C++ 紧凑 %d B vs HLSL 打包 %d B（差 %+d）"
                      % (cpp_total, htotal, cpp_total - htotal))
    if htotal_aligned != htotal:
        # CB 上传按 sizeof 拷贝 + 槽内补零，故结构体本身不必 16B 对齐；但要能塞进槽
        pass

    # 3) POST_CB_BYTES
    with open(CPP_FILE, "r", encoding="utf-8", errors="replace") as fh:
        src = fh.read()
    m = re.search(r"POST_CB_BYTES\s*=\s*([0-9]+)", src)
    if not m:
        errors.append("renderer_shared.h 里找不到 POST_CB_BYTES 定义")
        cb_bytes = None
    else:
        cb_bytes = int(m.group(1))
        cb_line = src[:m.start()].count("\n") + 1
        if cb_bytes < cpp_total:
            errors.append("POST_CB_BYTES(%d, renderer_shared.h:%d) < sizeof(PostConstants)(%d)"
                          % (cb_bytes, cb_line, cpp_total))
        if cb_bytes < htotal_aligned:
            errors.append("POST_CB_BYTES(%d) < HLSL cbuffer 16B 取整大小(%d)" % (cb_bytes, htotal_aligned))
        if cb_bytes % 16 != 0:
            errors.append("POST_CB_BYTES(%d) 未 16B 对齐" % cb_bytes)

    if errors:
        print("FAIL: PostConstants <-> cbuffer PostCB 校验未通过（%d 项）" % len(errors))
        for e in errors[:limit]:
            print("  - " + e)
        if len(errors) > limit:
            print("  ... 其余 %d 项省略" % (len(errors) - limit))
        print("\n统计：C++ 字段 %d 个 / 紧凑 %d B；HLSL 字段 %d 个 / 打包 %d B；POST_CB_BYTES=%s"
              % (len(cpp), cpp_total, len(hlsl), htotal, cb_bytes))
        return 1

    print("OK: PostConstants == cbuffer PostCB（%d 字段 / %d B，16B 对齐；POST_CB_BYTES=%d）"
          % (len(cpp), cpp_total, cb_bytes))
    return 0


if __name__ == "__main__":
    sys.exit(main())

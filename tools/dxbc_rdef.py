# -*- coding: utf-8 -*-
r"""解析 DXBC 的 RDEF chunk，把 cbN[i].xyzw 槽位映射回 uniform 名字。

为什么需要：fxc 反汇编出来的 asm 只写 cb0[2].x 这类槽位，没有名字；而 uni 里一股脑
SetFloat("_SizeX") 那种映射必须落到具体槽位才敢抄。RDEF 里保留着变量名 + byte offset。
用法: python dxbc_rdef.py <file.dxbc> [more.dxbc ...]
"""
import struct, sys


def u32(b, o):
    return struct.unpack_from("<I", b, o)[0]


def name_off(b, base, off):
    p = base + off
    e = b.index(b"\x00", p)
    return b[p:e].decode("utf-8", "replace")


def parse(path):
    b = open(path, "rb").read()
    assert b[:4] == b"DXBC", "not a DXBC"
    total = u32(b, 24)
    nch = u32(b, 28)
    offs = [u32(b, 32 + 4 * i) for i in range(nch)]
    rdef = None
    for o in offs:
        fourcc = b[o:o + 4]
        size = u32(b, o + 4)
        if fourcc == b"RDEF":
            rdef = (o + 8, size)
            break
    if rdef is None:
        print(path, ": no RDEF")
        return
    base, size = rdef
    cbcount = u32(b, base)
    cboffs = [u32(b, base + 4 + 4 * i) for i in range(cbcount)]
    bindcount = u32(b, base + 4 + 4 * cbcount)
    print("=" * 70)
    print(path, "| shader bytes", len(b), "| cbuffers", cbcount)
    for ci, co in enumerate(cboffs):
        p = base + co
        nm = name_off(b, base, u32(b, p))
        varcount = u32(b, p + 4)
        varoff = u32(b, p + 8)
        cbsize = u32(b, p + 12)
        print("CB%d [%s] size=%d vars=%d assemble_slots=%d" % (ci, nm, cbsize, varcount, (cbsize + 15) // 16))
        vp = p + varoff
        rows = []
        for vi in range(varcount):
            q = vp + 24 * vi
            vn = name_off(b, base, u32(b, q))
            start = u32(b, q + 4)
            vsize = u32(b, q + 8)
            flags = u32(b, q + 12)
            toff = u32(b, q + 16)
            t = base + toff
            cls, typ, r, c, elems = struct.unpack_from("<5H", b, t)
            slot = start // 16
            col = (start % 16) // 4
            comp = "xyzw"
            span = ""
            if r == 1 and c == 1 and elems == 1:
                span = "%s[%d].%s" % (ci, slot, comp[col])
            else:
                if r == 1:
                    span = "%s[%d].%s" % (ci, slot, comp[col:col + c])
                else:
                    span = "%s[%d..%d]" % (ci, slot, slot + r * c * max(elems, 1) // 4)
            rows.append((start, vn, span, r, c, elems))
        for start, vn, span, r, c, elems in sorted(rows):
            print("   %-22s %-14s rows=%d cols=%d elems=%d" % (vn, span, r, c, elems))


for f in sys.argv[1:]:
    parse(f)

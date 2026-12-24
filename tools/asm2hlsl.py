#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""tools\\asm2hlsl.py —— 把 DXBC 反汇编（ps_4_0 / vs_4_0）自动导出成可读 HLSL 源文件。

为什么有它：`src\\filters` 下 79 个滤镜求值块是逐条照 `.asm` 手抄的（枚举注释里到处是
`colornoise_01.asm`），`post.hlsl` 里的像素运算是同一份抄写的产物。抄写是纯机械劳动，且容易
抄错通道/常量。本脚本把这段机械劳动自动化，产物是**候选源文件**：供人对照真值审阅后再接进
`post.hlsl`，脚本绝不改动现有已验证的实现。

用法：
    python tools\\asm2hlsl.py --check                        # 只统计：多少 asm 能全自动转、卡在哪
    python tools\\asm2hlsl.py --out src\\shaders\\gen_filters   # 批量导出 .hlsl
    python tools\\asm2hlsl.py --one colornoise_01              # 单个导出到 stdout（人工核对）

翻译原则：
  1. **一个寄存器一个 float4 变量**（T_r0、T_r1…），每条 asm 指令对应一行 HLSL 赋值，
     目标分量照抄原 mask（`T_r0.xy = ...`）。生成物与 asm 可逐行对照 —— 可核对性优先于可读性。
  2. **常量缓冲保留原索引**：`cb0[2].y` → 参数 `c2.y`，不猜参数名、不给默认值（默认值在 cs 证据里，
     由人补）。
  3. **不支持的指令不猜**：控制流（loop / if_nz / breakc_nz …）与未知 opcode 整份文件报
     Unsupported，计入 `--check` 的失败清单，交人接手。
"""

import argparse
import io
import os
import re
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SHADER_EV = os.path.join(ROOT, "temp", "evidence", "shaders")
SWZ = "xyzw"


class Unsupported(Exception):
    pass


def split_operands(s):
    """按顶层逗号切（括号内的逗号不切）。"""
    out, depth, cur = [], 0, ""
    for ch in s:
        if ch == "(":
            depth += 1
        elif ch == ")":
            depth -= 1
        if ch == "," and depth == 0:
            out.append(cur.strip())
            cur = ""
        else:
            cur += ch
    if cur.strip():
        out.append(cur.strip())
    return out


def strip_sat(op):
    if op.endswith("_sat"):
        return op[: -len("_sat")], True
    return op, False


_REG_RE = re.compile(r"^(r|v|o|t)(\d+)(?:\.([xyzw]{1,4}))?$")
_XARR_RE = re.compile(r"^x(\d+)\[(.+?)\]\.([xyzw]{1,4})$")
_ICB_RE = re.compile(r"^icb\[(.+?)\]\.([xyzw]{1,4})$")
_CB_RE = re.compile(r"^cb(\d+)\[(\d+)\]\.([xyzw]{1,4})$")
_LIT_RE = re.compile(r"^l\(([^)]*)\)$")


def vec_expr(parts):
    """把 n 个标量表达式拼成 floatN(...)；n==1 时直接给标量。"""
    n = len(parts)
    if n == 1:
        return parts[0]
    if n == 2:
        return "float2(%s, %s)" % tuple(parts)
    if n == 3:
        return "float3(%s, %s, %s)" % tuple(parts)
    return "float4(%s, %s, %s, %s)" % tuple(parts)


def _int_vec(parts):
    """整数版本的分量拼接：int2/int3/int4，避免被隐式提升成 float 再位重解释。"""
    n = len(parts)
    if n == 1:
        return parts[0]
    return "int%d(%s)" % (n, ", ".join(parts))


def swz_chain(base, sw):
    """base 上套 swizzle：长度相同就 .sw，否则按 sw 逐分量拼 floatN。"""
    return "%s.%s" % (base, sw)


def sw_take(base, sw, n, mask="xyzw"):
    """按 DXBC 语义取源操作数的 n 个分量。

    - 长度 1 → 广播（`r0.z` 用于 4 分量 dst 就是 zzzz）。
    - 长度 ≥4 → 完整 swizzle，**分量由 dst 的 mask 位置决定**：
      `iadd r3.zw, r0.wwww, l(0,0,-1,1)` 里 dst.z 取的是第 3 个立即数，不是第 1 个。
    - 长度 2–3 → 反汇编只写了前 n 位，按前 n 个取。
    """
    if len(sw) == 1:
        return vec_expr(["%s.%s" % (base, sw[0])] * n)
    if len(sw) >= 4:
        comps = [sw[SWZ.index(c)] for c in mask[:n]]
        if len(set(comps)) == 1:
            return "%s.%s" % (base, comps[0] * n)
        if len(comps) > 1:
            i0 = SWZ.index(comps[0])
            if comps == list(SWZ[i0:i0 + len(comps)]):
                return "%s.%s" % (base, "".join(comps))
        return vec_expr(["%s.%s" % (base, c) for c in comps])
    return "%s.%s" % (base, sw[:n])


def parse_imm(tok):
    """DXBC 立即数：十进制或 0xXXXXXXXX（IEEE754 位模式，fxc /Od 常见）。"""
    tok = tok.strip()
    if tok.lower().startswith("0x"):
        bits = int(tok, 16) & 0xFFFFFFFF
        v = struct.unpack("<f", struct.pack("<I", bits))[0]
        if v != v or v in (float("inf"), float("-inf")):
            raise Unsupported("立即数是 inf/nan: %s" % tok)
        return v
    return float(tok)


class Gen:
    def __init__(self, name, asm_text):
        self.name = name
        self.out = []
        self.regs = set()      # 需要声明的 rN / oN
        self.vin = set()       # 用到的 vN 输入
        self.cbs = {}          # CB 号 -> 行数（dcl_constantbuffer CB1[21] ⇒ {1: 21}）
        self.xarr = {}         # dcl_indexableTemp x0[6] ⇒ {0: 6}
        self.icb = []          # dcl_immediateConstantBuffer 的向量表（shader 内嵌真值）
        self.v_prefix = ""     # vs 里 vN 落在局部 T_vN；ps 里 vN 就是参数
        self.cur_mask = "xyzw" # 当前指令 dst 的 mask（决定源操作数取哪几个分量）
        self.warn = []
        self.textures = []     # (dst, uv, tex, samp, kind, lod)
        self.tex = set()       # 用到的 Texture2D 名（t0…）
        self.samp = set()      # 用到的 SamplerState 名（s0…）
        self.depth = 0         # 花括号层级（loop / if_nz），只影响缩进

    def emit(self, s):
        self.out.append("    " * (1 + self.depth) + s)

    # ---------- 操作数 ----------
    def operand(self, op, n):
        """返回长度 n 的表达式。n 是该条指令的目标分量数（DXBC 按目标维度广播）。"""
        op = op.strip()
        if op == "null":
            return None
        neg = False
        if op.startswith("-"):
            neg = True
            op = op[1:].strip()
        if op.startswith("|") and op.endswith("|"):
            return "abs(%s)" % self.operand(op[1:-1], n)

        def done(e):
            return "(-%s)" % e if neg else e

        m = _LIT_RE.match(op)
        if m:
            # fxc 反汇编的显示约定：float 立即数带小数点（l(1.000000)），整数不带（l(-2) / l(2,1,0,0)）。
            # 整数常量的位模式就是它的补码，写 1.0 会得到一个完全不同的浮点值（0x3F800000 vs 0x00000001），
            # 所以这里必须 asfloat(int) 还原位模式；只有 0 例外（两种解释同值）。
            parts = []
            for tok in split_operands(m.group(1)):
                tok = tok.strip()
                if re.fullmatch(r"-?\d+", tok):
                    iv = int(tok)
                    parts.append("0.0" if iv == 0 else "asfloat(%d)" % iv)
                else:
                    parts.append(repr(parse_imm(tok)))
            if len(parts) == 1:             # 标量立即数 ⇒ 广播
                return done(parts[0] if n == 1 else vec_expr([parts[0]] * n))
            parts += ["0.0"] * (4 - len(parts))
            # 4 分量立即数与 dst mask 按位置对齐：dst.z 取第 3 个，不是第 1 个
            return done(vec_expr([parts[SWZ.index(c)] for c in self.cur_mask[:n]]))

        m = _CB_RE.match(op)
        if m:
            idx, row, sw = m.groups()
            self.cbs.setdefault(int(idx), int(row) + 1)
            return done(sw_take("cb%s[%s]" % (idx, row), sw, n, self.cur_mask))

        m = _REG_RE.match(op)
        if m:
            reg, num, sw = m.groups()
            sw = sw or "xyzw"
            if reg == "v":
                self.vin.add(int(num))
                base = self.v_prefix + ("v%s" % num)
            elif reg == "t":
                raise Unsupported("纹理寄存器当数值读: %s" % op)
            else:
                base = "T_%s%s" % (reg, num)
                self.regs.add("%s%s" % (reg, num))
            return done(sw_take(base, sw, n, self.cur_mask))

        m = _ICB_RE.match(op)          # dcl_immediateConstantBuffer 的动态索引
        if m:
            idx, sw = m.groups()
            return done(sw_take("icb[%s]" % self.idx_expr(idx), sw, n, self.cur_mask))

        m = _XARR_RE.match(op)          # 索引临时数组 x0[r3.x+0].x（dcl_indexableTemp）
        if m:
            slot, idx, sw = m.groups()
            self.xarr.setdefault(int(slot), 0)
            return done(sw_take("T_x%s[%s]" % (slot, self.idx_expr(idx)), sw, n, self.cur_mask))
        raise Unsupported("无法解析操作数: %s" % op)

    def int_operand(self, op, n, conv="asint"):
        """整数上下文取操作数：立即数按**整数值**用（不是位模式），寄存器则 conv 还原。"""
        op = op.strip()
        if re.match(r"^-?\d+$", op):     # 裸整数（数组下标里的 `x0[5]`）
            return op
        neg = False
        if op.startswith("-"):
            neg = True
            op = op[1:].strip()
        m = _LIT_RE.match(op)
        if m:
            vals = [parse_imm(x) for x in split_operands(m.group(1))]
            if len(vals) == 1:
                vals = vals * 4
            else:
                vals = vals + [0.0] * (4 - len(vals))
            # 与 operand 同一规则：4 分量立即数按 dst mask 位置取（dst.z ← 第 3 个）
            ints = [str(int(round(v))) for v in
                    (vals[SWZ.index(c)] for c in self.cur_mask[:n])]
            return ("-" if neg else "") + _int_vec(ints)
        e = self.operand(op, n)
        return ("(-%s(%s))" % (conv, e)) if neg else ("%s(%s)" % (conv, e))

    def idx_expr(self, s):
        """`icb[r4.y + 0]` / `x0[r3.x + 0]` 的索引部分 → 整数表达式（裸数字原样保留）。"""
        out = []
        for p in (x.strip() for x in s.split("+")):
            if not p:
                continue
            out.append(p if re.match(r"^-?\d+$", p) else self.int_operand(p, 1))
        return " + ".join(out) or "0"

    def dst(self, op):
        op = op.strip()
        m = _REG_RE.match(op)
        if m:
            reg, num, sw = m.groups()
            key = "%s%s" % (reg, num)
            self.regs.add(key)
            return "T_%s" % key, (sw or "xyzw")
        m = _XARR_RE.match(op)
        if m:
            slot, idx, sw = m.groups()
            self.xarr.setdefault(int(slot), 0)
            return "T_x%s[%s]" % (slot, self.idx_expr(idx)), (sw or "xyzw")
        raise Unsupported("无法解析目标: %s" % op)

    # ---------- 一条指令 ----------
    def instr(self, s):
        toks = s.split(None, 1)
        opcode = toks[0]
        rest = toks[1] if len(toks) > 1 else ""
        base, sat = strip_sat(opcode)
        base = base.lower()      # asm 里是 dcl_indexableTemp / dcl_immediateConstantBuffer 这种混合大小写

        if base.startswith("dcl_"):
            m = re.match(r"CB(\d+)\[(\d+)\]", rest)
            if m:
                # cb0 与 cb1 是**两个不同的常量缓冲**，必须分开成两个数组参数，不能都映射成 cN
                self.cbs[int(m.group(1))] = max(self.cbs.get(int(m.group(1)), 0), int(m.group(2)))
            # dcl_indexableTemp x0[6], 4 —— 可索引临时数组，行数记下来当 HLSL 数组长度
            m = re.match(r"x(\d+)\[(\d+)\]", rest)
            if m and "indexabletemp" in base:
                self.xarr[int(m.group(1))] = max(self.xarr.get(int(m.group(1)), 0), int(m.group(2)))
            m = re.search(r"\b(t\d+)\b", rest) if "texture" in base else None
            if m:
                self.tex.add(m.group(1))
            m = re.match(r"(s\d+)", rest) if "sampler" in base else None
            if m:
                self.samp.add(m.group(1))
            return

        if base in ("ret", "nop"):
            return

        if base in ("loop", "endloop", "break", "continue", "breakc_nz", "breakc_z",
                    "if_nz", "if_z", "else", "endif", "switch", "case", "endswitch",
                    "discard", "discard_nz"):
            # DXBC 控制流：loop … breakc_nz … endloop 是 do-while 形状，直译成 for(;;)
            args0 = rest.strip()
            if base == "loop":
                self.emit("for (;;) {   // loop")
                self.depth += 1
            elif base == "endloop":
                self.depth = max(0, self.depth - 1)
                self.emit("}   // endloop")
            elif base == "breakc_nz":
                self.emit("if (%s != 0) break;" % self.operand(args0, 1))
            elif base == "breakc_z":
                self.emit("if (%s == 0) break;" % self.operand(args0, 1))
            elif base == "break":
                self.emit("break;")
            elif base == "continue":
                self.emit("continue;")
            elif base == "if_nz":
                self.emit("if (%s != 0) {   // if_nz" % self.operand(args0, 1))
                self.depth += 1
            elif base == "if_z":
                self.emit("if (%s == 0) {   // if_z" % self.operand(args0, 1))
                self.depth += 1
            elif base == "else":
                self.depth = max(0, self.depth - 1)
                self.emit("} else {")
                self.depth += 1
            elif base == "endif":
                self.depth = max(0, self.depth - 1)
                self.emit("}   // endif")
            else:
                raise Unsupported("控制流 %s" % opcode)
            return

        ops = split_operands(rest)

        # udiv/idiv 有两个目标：商和余数，任一可为 null
        if base in ("udiv", "idiv"):
            conv = "asuint" if base == "udiv" else "asint"
            q_raw, rem_raw = ops[0], ops[1]
            n = 1
            for t in (q_raw, rem_raw):
                if t.strip() != "null":
                    _, m0 = self.dst(t)
                    n = len(m0)
                    break
            a = self.int_operand(ops[2], n, conv)
            b = self.int_operand(ops[3], n, conv)
            if q_raw.strip() != "null":
                dq, mq = self.dst(q_raw)
                self.emit("%s.%s = asfloat(%s / %s);   // %s 商" % (dq, mq, a, b, base))
            if rem_raw.strip() != "null":
                dr, mr = self.dst(rem_raw)
                self.emit("%s.%s = asfloat(%s %% %s);   // %s 余数" % (dr, mr, a, b, base))
            return

        dst_raw, args = ops[0], ops[1:]

        # `sincos null, r0.w, r0.w` —— 只要 cos，正弦结果丢弃
        if dst_raw.strip() == "null":
            if base == "sincos":
                if args[0].strip() != "null":
                    d2, m2 = self.dst(args[0])
                    self.emit("%s.%s = cos(%s);" % (d2, m2, self.operand(args[1], len(m2))))
                return
            raise Unsupported("目标为 null: %s" % opcode)

        d, mask = self.dst(dst_raw)
        n = len(mask)
        self.cur_mask = mask

        def sat_wrap(e):
            return "saturate(%s)" % e if sat else e

        def put(expr):
            self.emit("%s.%s = %s;" % (d, mask, sat_wrap(expr)))

        if base == "mov":
            put(self.operand(args[0], n))
        elif base in ("add", "mul", "min", "max", "div"):
            a, b = self.operand(args[0], n), self.operand(args[1], n)
            put({"add": "%s + %s", "mul": "%s * %s", "min": "min(%s, %s)",
                 "max": "max(%s, %s)", "div": "%s / %s"}[base] % (a, b))
        elif base == "mad":
            a, b, c = (self.operand(x, n) for x in args[:3])
            put("%s * %s + %s" % (a, b, c))
        elif base in ("dp2", "dp3", "dp4"):
            k = int(base[-1])
            keep, self.cur_mask = self.cur_mask, "xyzw"   # 点积取源的前 k 分量，与 dst mask 无关
            a, b = self.operand(args[0], k), self.operand(args[1], k)
            self.cur_mask = keep
            put("dot(%s, %s)" % (a, b))
        elif base == "sincos":
            # 语法：sincos dst_sin, dst_cos|null, src —— 对 src 的**每个分量**分别求 sin/cos
            keep, self.cur_mask = self.cur_mask, "xyzw"
            src = self.operand(args[1], n)
            self.cur_mask = keep
            self.emit("%s.%s = sin(%s);" % (d, mask, src))
            if args[0].strip() != "null":
                d2, m2 = self.dst(args[0])
                self.emit("%s.%s = cos(%s);" % (d2, m2, self.operand(args[1], len(m2))))
        elif base == "frc":
            put("frac(%s)" % self.operand(args[0], n))
        elif base in ("sqrt", "rsq", "log", "exp"):
            fn = {"sqrt": "sqrt", "rsq": "rsqrt", "log": "log2", "exp": "exp2"}[base]
            put("%s(%s)" % (fn, self.operand(args[0], n)))
        elif base in ("round_ni", "round_z", "round_pi"):
            fn = {"round_ni": "round", "round_z": "trunc", "round_pi": "ceil"}[base]
            put("%s(%s)" % (fn, self.operand(args[0], n)))
        elif base == "movc":
            # DXBC 语义：movc dst, src0, src1, src2  ⇒  dst = src0 ? src1 : src2
            # （6.566 修正：此前写成 cond ? args[2] : args[1]，把两个分支对调了 ——
            #   Crosshatch 的 sat_c 就是这样被读反的，靠 asm 手工复核才发现）
            cond = self.operand(args[0], n)
            a = self.operand(args[1], n)   # cond 非 0 时取
            b = self.operand(args[2], n)   # cond 为 0 时取
            put("%s != 0 ? %s : %s" % (cond, a, b))
        elif base in ("lt", "ge", "eq", "ne"):
            a, b = self.operand(args[0], n), self.operand(args[1], n)
            sym = {"lt": "<", "ge": ">=", "eq": "==", "ne": "!="}[base]
            put("%s %s %s ? 1.0 : 0.0" % (a, sym, b))
        elif base in ("ineg", "not"):
            a = self.int_operand(args[0], n)
            put("asfloat(%s%s)" % ("~" if base == "not" else "-", a))
        elif base in ("ushr", "ishl"):
            # 位移（digitalmatrix 的 hash / 算法用）
            a = self.int_operand(args[0], n, "asuint")
            b = self.int_operand(args[1], n)
            put("asfloat(%s %s %s)" % (a, ">>" if base == "ushr" else "<<", b))
        elif base in ("imax", "imin"):
            a = self.int_operand(args[0], n)
            b = self.int_operand(args[1], n)
            put("asfloat(%s(%s, %s))" % ("max" if base == "imax" else "min", a, b))
        elif base in ("and", "or", "xor"):
            # DXBC 的 and/or/xor 是**对 float 寄存器的按位**运算（0xFFFFFFFF 掩码语义），
            # 这里按位忠实翻译：立即数取位模式（asint(0.75) = 0x3F400000），不是布尔近似。
            a, b = self.operand(args[0], n), self.operand(args[1], n)
            op = {"and": "&", "or": "|", "xor": "^"}[base]
            put("asfloat(asint(%s) %s asint(%s))" % (a, op, b))
        elif base in ("sample", "sample_l", "sample_b"):
            keep, self.cur_mask = self.cur_mask, "xyzw"   # uv 固定取 xy
            uv = self.operand(args[0], 2)
            self.cur_mask = keep
            tex = args[1].split(".")[0]
            samp = args[2].split(".")[0]
            if base == "sample_l":
                self.emit("%s.%s = %s.SampleLevel(%s, %s, %s);"
                                % (d, mask, tex, samp, uv, self.operand(args[3], 1)))
            elif base == "sample_b":
                self.emit("%s.%s = %s.SampleBias(%s, %s, %s);"
                                % (d, mask, tex, samp, uv, self.operand(args[3], 1)))
            else:
                self.emit("%s.%s = %s.Sample(%s, %s);" % (d, mask, tex, samp, uv))
            self.textures.append("%s/%s" % (tex, samp)) if ("%s/%s" % (tex, samp)) not in self.textures else None
        elif base in ("itof", "ftoi", "ftou"):
            # 注意别写成 asint/asfloat：ftoi 是「数值截断」，itof 是「数值转浮点」。
            # 整数结果按位模式塞回 float4 变量，和本文件 asint()/int_operand() 配对。
            if base == "itof":
                put("(float)(%s)" % self.int_operand(args[0], n))
            elif base == "ftoi":
                put("asfloat((int)(%s))" % self.operand(args[0], n))
            else:
                put("asfloat((uint)(%s))" % self.operand(args[0], n))
        elif base in ("ige", "ilt", "ieq", "ine"):
            a, b = self.int_operand(args[0], n), self.int_operand(args[1], n)
            sym = {"ige": ">=", "ilt": "<", "ieq": "==", "ine": "!="}[base]
            put("(%s %s %s) ? 1.0 : 0.0" % (a, sym, b))
        elif base in ("iadd", "imad"):
            a = self.int_operand(args[0], n)
            b = self.int_operand(args[1], n)
            if base == "iadd":
                e = "asfloat(%s + %s)" % (a, b)
            else:
                c = self.int_operand(args[2], n)
                e = "asfloat(%s * %s + %s)" % (a, b, c)
            put(e)
        else:
            raise Unsupported("未知指令 %s" % opcode)


def parse_signature(asm):
    """解析 asm 顶部的 Input / Output signature 注释块 → (输入表, 输出表)。

    每项 = (Name, Index, Mask, Register, SysValue)。没有签名块时返回空表。
    这块是 fxc 反汇编自带的真值，比从指令猜 v/o 语义可靠。
    """
    ins, outs, cur = [], [], None
    for raw in asm.splitlines():
        s = raw.rstrip()
        if not s.startswith("//"):
            if not s.strip():
                cur = None
            continue
        key = s[2:].strip()
        if key.startswith("Input signature"):
            cur = ins
            continue
        if key.startswith("Output signature"):
            cur = outs
            continue
        if cur is None:
            continue
        t = key.split()
        if len(t) < 6 or t[0] == "Name" or set(t[0]) <= set("-"):
            continue
        try:
            cur.append((t[0], int(t[1]), t[2], int(t[3]), t[4]))
        except ValueError:
            continue
    return ins, outs


def parse_icb(asm):
    """解析 `dcl_immediateConstantBuffer { {...}, {...} }` 的数据 → [(x,y,z,w), …]。

    这是 shader 里**内嵌的真值表**（比如 12-tap 采样偏移），比任何外部证据都可靠，
    所以生成成 `static const float4 icb[N]`，动态索引直接查表。
    """
    i = asm.find("dcl_immediateConstantBuffer")
    if i < 0:
        return []
    j = asm.find("{", i)
    if j < 0:
        return []
    depth, k = 0, j
    while k < len(asm):
        if asm[k] == "{":
            depth += 1
        elif asm[k] == "}":
            depth -= 1
            if depth == 0:
                break
        k += 1
    body = asm[j:k + 1]
    rows = []
    for row in re.findall(r"\{([^{}]*)\}", body):
        vals = [v.strip() for v in row.split(",") if v.strip()]
        if len(vals) != 4:
            continue
        try:
            rows.append(tuple(parse_imm(v) for v in vals))
        except (Unsupported, ValueError):
            return []
    return rows


def _sem(name, idx, sysval):
    """语义名：SV_* 直接用，其余 Name+Index。"""
    return name if name.startswith("SV_") else "%s%d" % (name, idx)


def gen_one(path, name=None):
    asm = io.open(path, encoding="utf-8", errors="replace").read()
    name = name or os.path.splitext(os.path.basename(path))[0]
    g = Gen(name, asm)

    profile = "?"
    for raw in asm.splitlines():
        s = raw.strip()
        if re.match(r"^(ps_|vs_|cs_)", s):
            profile = s
            break
    g.v_prefix = "T_" if profile.startswith("vs_") else ""
    g.icb = parse_icb(asm)
    for raw in asm.splitlines():
        s = raw.strip()
        if not s or s.startswith("//") or s.startswith("#"):
            continue
        if not re.match(r"^[a-z]", s):   # fxc banner（"Microsoft (R) ..." / "Copyright"）
            continue
        if re.match(r"^(ps_|vs_|cs_)", s):
            profile = s
            continue
        try:
            g.instr(s)
        except Unsupported as e:
            raise Unsupported("%s  [asm 行] %s" % (e, s))

    ins, outs = parse_signature(asm)
    is_vs = profile.startswith("vs_")
    fname = name.replace("-", "_").replace(".", "_")

    cb_params = ["float4 cb%d[%d]" % (k, g.cbs[k]) for k in sorted(g.cbs)]
    decls = sorted(g.regs, key=lambda k: (k[0], [int(x) for x in re.findall(r"\d+", k)]))

    def _mask_type(mask):
        return {1: "float", 2: "float2", 3: "float3", 4: "float4"}[len(mask)]

    L = []
    L.append("// %s —— tools\\asm2hlsl.py 从 temp\\evidence\\shaders\\%s 自动导出（%s）"
             % (name, os.path.basename(path), profile))
    L.append("// **未经人工核对**：%s" % (
        "这是**顶点着色器**，接入管线前必须逐行对照 asm 与真值截图。" if is_vs
        else "接入 post.hlsl 前必须逐行对照 asm 与真值截图。"))
    if ins:
        L.append("// 输入：%s" % ", ".join(
            "%s(%s) = v%d" % (_sem(*x[:2], x[4]), x[2], x[3]) for x in ins))
    if outs:
        L.append("// 输出：%s" % ", ".join(
            "%s(%s) = o%d" % (_sem(*x[:2], x[4]), x[2], x[3]) for x in outs))
    L.append("// 常量缓冲：%s（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）"
             % (", ".join(cb_params) if cb_params else "无"))
    L.append("// 纹理/采样器：%s" % (", ".join(g.textures) if g.textures else "无"))
    for t in sorted(g.tex):
        L.append("Texture2D %s : register(%s);" % (t, t))
    for s in sorted(g.samp):
        L.append("SamplerState %s : register(%s);" % (s, s))
    # 常量缓冲必须是 cbuffer 而不是入口参数：入口参数一律要求语义（vs 直接报 X3502）
    for k in sorted(g.cbs):
        L.append("cbuffer CB%d : register(b%d) { float4 cb%d[%d]; };"
                 % (k, k, k, g.cbs[k]))
    if g.icb:
        # 内嵌立即常量缓冲：原版把采样偏移/权重直接编译进 shader，这里原样落地成常量表
        L.append("static const float4 icb[%d] = {" % len(g.icb))
        for ri, row in enumerate(g.icb):
            L.append("    float4(%s),   // icb[%d]" % (", ".join(repr(v) for v in row), ri))
        L.append("};")
    if g.tex or g.cbs or g.icb:
        L.append("")

    if is_vs and ins and outs:
        # VS：按签名块生成真 struct，v 传进 T_vN，o 收集成 VSOut
        L.append("struct VSIn {")
        for (nm, idx, mask, reg, sv) in ins:
            L.append("    float4 v%d : %s;   // mask %s" % (reg, _sem(nm, idx, sv), mask))
        L.append("};")
        L.append("")
        # 输出签名里可能有两个语义共用同一个寄存器（TEXCOORD0/1 落在 reg0.xy / reg0.zw），
        # 这时成员必须拆开并按 mask 取分量，不能都叫 o0。
        reg_count = {}
        for (nm, idx, mask, reg, sv) in outs:
            reg_count[reg] = reg_count.get(reg, 0) + 1
        L.append("struct VSOut {")
        out_members = []
        for (nm, idx, mask, reg, sv) in outs:
            sem = _sem(nm, idx, sv)
            member = ("o%d" % reg if reg_count[reg] == 1
                      else "o%d_%s" % (reg, re.sub(r"\W", "", sem)))
            out_members.append((member, reg, mask))
            L.append("    %s %s : %s;   // 源 o%d，mask %s"
                     % (_mask_type(mask), member, sem, reg, mask))
        L.append("};")
        L.append("")
        L.append("VSOut FX_%s(VSIn i)" % fname)
        L.append("{")
        for v in sorted(g.vin):
            L.append("    float4 T_v%d = i.v%d;" % (v, v))
        for k in decls:
            L.append("    float4 T_%s;" % k)
        for slot, cnt in sorted(g.xarr.items()):
            L.append("    float4 T_x%d[%d];   // dcl_indexableTemp" % (slot, max(cnt, 4)))
        L.extend(g.out)
        L.append("")
        L.append("    VSOut o;")
        for (member, reg, mask) in out_members:
            if "o%d" % reg in g.regs:
                L.append("    o.%s = T_o%d.%s;" % (member, reg, mask))
        L.append("    return o;")
        L.append("}")
        return "\n".join(L) + "\n", g

    # PS（或没有签名块的）：单返回值，vN 直接当参数（常量缓冲已是 cbuffer）
    params = ["float4 v%d" % i for i in sorted(g.vin)]
    if not params:
        params = ["float4 v0"]
    o = "o0" if "o0" in g.regs else ("o1" if "o1" in g.regs else "o0")
    L.append("float4 FX_%s(%s)" % (fname, ", ".join(params)))
    L.append("{")
    for k in decls:
        L.append("    float4 T_%s;" % k)
    for slot, cnt in sorted(g.xarr.items()):
        L.append("    float4 T_x%d[%d];   // dcl_indexableTemp" % (slot, max(cnt, 4)))
    L.extend(g.out)
    L.append("")
    L.append("    return T_%s;" % o)
    L.append("}")
    return "\n".join(L) + "\n", g


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--out", default="")
    ap.add_argument("--one", default="")
    ap.add_argument("--dir", default=SHADER_EV)
    args = ap.parse_args()

    if args.one:
        p = args.one if os.path.exists(args.one) else os.path.join(SHADER_EV, args.one + ".asm")
        txt, g = gen_one(p)
        sys.stdout.write(txt)
        return 0

    files = sorted(os.path.join(args.dir, f) for f in os.listdir(args.dir) if f.endswith(".asm"))
    ok, bad = [], []
    for p in files:
        try:
            ok.append(gen_one(p))
        except Unsupported as e:
            bad.append((p, str(e)))
        except Exception as e:  # noqa
            bad.append((p, "%s: %s" % (type(e).__name__, e)))

    print("asm 共 %d 个：可导出 %d，卡住 %d" % (len(files), len(ok), len(bad)))
    reasons = {}
    for p, why in bad:
        reasons.setdefault(why.split(":")[0], []).append(os.path.basename(p))
    print("\n卡住原因：")
    for k, v in sorted(reasons.items(), key=lambda kv: -len(kv[1])):
        print("  %-34s %3d 个   例: %s" % (k, len(v), ", ".join(v[:4])))

    if args.out and ok:
        os.makedirs(args.out, exist_ok=True)
        for txt, g in ok:
            with io.open(os.path.join(args.out, "FX_%s.hlsl" % g.name), "w",
                         encoding="utf-8", newline="\n") as f:
                f.write(txt)
        print("\n已导出 %d 个 .hlsl -> %s" % (len(ok), args.out))
    return 0


if __name__ == "__main__":
    sys.exit(main())

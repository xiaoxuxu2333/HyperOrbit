#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""tools\\dxbc2asm.py —— 用系统自带的 d3dcompiler_47.dll 把 .dxbc 反汇编成 .asm。

为什么不用 fxc：fxc 只能编译，不能*反*汇编（`/Fc` 要源码）。D3DDisassemble 是唯一官方入口，
它在 `C:\\Windows\\System32\\d3dcompiler_47.dll`，支持 SM4/SM5 的 ps_4_0 / vs_4_0 / ps_5_0 …
本脚本是 `tools\\asm2hlsl.py` 的上游：dxbc --(本脚本)--> asm --(asm2hlsl)--> 可读 HLSL。

用法：
    python tools\\dxbc2asm.py --in temp\\filter_batch\\dxbc --out temp\\evidence\\asm_dxbc
    python tools\\dxbc2asm.py --in <dir> --out <dir> --prefix raw_          # 给无名文件加前缀
    python tools\\dxbc2asm.py --check --in <dir>                            # 只统计，不落地

设计：一个 dxbc 一个 asm，文件名 = 前缀 + 原 basename。反汇编失败（不是 DXBC / 加密 / 未知版本）
原样报出来，不跳过、不写空文件。
"""

import argparse
import ctypes
import ctypes.wintypes as wt
import io
import os
import sys

DLL_CANDIDATES = [
    os.path.join(os.environ.get("SystemRoot", r"C:\Windows"), "System32", "d3dcompiler_47.dll"),
    "d3dcompiler_47.dll",
]


def load_dll():
    for p in DLL_CANDIDATES:
        try:
            return ctypes.WinDLL(p)
        except OSError:
            continue
    return None


class Blob:
    """ID3DBlob 的最小包装：只取指针/长度，然后 Release。"""

    def __init__(self, ptr):
        self.ptr = ptr

    def _fn(self, idx, restype, *argtypes):
        vtbl = ctypes.cast(self.ptr, ctypes.POINTER(ctypes.POINTER(ctypes.c_void_p))).contents
        return ctypes.WINFUNCTYPE(restype, ctypes.c_void_p, *argtypes)(vtbl[idx])

    def data(self):
        get_ptr = self._fn(3, ctypes.c_void_p)
        get_size = self._fn(4, ctypes.c_size_t)
        size = get_size(self.ptr)
        buf = get_ptr(self.ptr)
        return ctypes.string_at(buf, size)

    def release(self):
        rel = self._fn(2, ctypes.c_ulong)
        rel(self.ptr)


def disassemble(dll, blob_bytes, flags=0):
    """返回 asm 文本；失败抛 RuntimeError(带 HRESULT)。"""
    buf = ctypes.create_string_buffer(blob_bytes, len(blob_bytes))
    out = ctypes.c_void_p()
    try:
        hr = dll.D3DDisassemble(ctypes.cast(buf, ctypes.c_void_p), len(blob_bytes),
                                flags, None, ctypes.byref(out))
    except OSError as e:
        raise RuntimeError("D3DDisassemble 调用失败: %s" % e)
    if hr != 0:
        raise RuntimeError("D3DDisassemble HRESULT=0x%08X" % (hr & 0xFFFFFFFF))
    if not out:
        raise RuntimeError("D3DDisassemble 返回空 blob")
    b = Blob(out)
    try:
        raw = b.data()
    finally:
        b.release()
    return raw.decode("utf-8", errors="replace")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--in", dest="indir", required=True)
    ap.add_argument("--out", default="")
    ap.add_argument("--prefix", default="")
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--comments", action="store_true",
                    help="打开 D3D_DISASM_ENABLE_DEFAULT_COMMENT（0x2），默认关")
    args = ap.parse_args()

    dll = load_dll()
    if not dll:
        print("找不到 d3dcompiler_47.dll")
        return 2
    dll.D3DDisassemble.argtypes = [ctypes.c_void_p, ctypes.c_size_t, ctypes.c_uint,
                                   ctypes.c_char_p, ctypes.POINTER(ctypes.c_void_p)]
    dll.D3DDisassemble.restype = ctypes.c_long   # 用 HRESULT 会被 ctypes 自动抛 OSError，拿不到码

    files = sorted(f for f in os.listdir(args.indir) if f.lower().endswith(".dxbc"))
    if not files:
        print("没有 .dxbc：%s" % args.indir)
        return 2
    flags = 0x2 if args.comments else 0

    ok, bad = [], []
    for f in files:
        p = os.path.join(args.indir, f)
        try:
            txt = disassemble(dll, open(p, "rb").read(), flags)
        except RuntimeError as e:
            bad.append((f, str(e)))
            continue
        ok.append((args.prefix + os.path.splitext(f)[0] + ".asm", txt))

    # 统计 profile 分布，顺手看有没有 vs（和 6.563 一样，别把 VS 当 PS）
    prof = {}
    for _, txt in ok:
        for ln in txt.splitlines():
            s = ln.strip()
            if s[:3] in ("ps_", "vs_", "cs_", "gs_", "hs_", "ds_"):
                prof[s] = prof.get(s, 0) + 1
                break

    print("dxbc 共 %d 个：反汇编成功 %d，失败 %d" % (len(files), len(ok), len(bad)))
    print("profile 分布：%s" % (", ".join("%s=%d" % kv for kv in sorted(prof.items())) or "无"))
    if bad:
        print("\n失败明细：")
        for f, why in bad:
            print("  %-46s %s" % (f, why))

    if args.check:
        return 0 if not bad else 1

    if args.out:
        os.makedirs(args.out, exist_ok=True)
        for name, txt in ok:
            with io.open(os.path.join(args.out, name), "w", encoding="utf-8", newline="\n") as fp:
                fp.write(txt)
        print("\n已写出 %d 个 .asm -> %s" % (len(ok), args.out))
    return 0 if not bad else 1


if __name__ == "__main__":
    sys.exit(main())

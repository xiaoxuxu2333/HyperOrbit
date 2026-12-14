#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""把 src/shaders/*.hlsl 原文包成 C++ raw string 头文件。

设计约束（不可违反）：
  * D3DCompile 收到的字符串必须与拆分前逐字节相同 => 包裹格式固定为
        R"HLSL( <CRLF> <正文> <CRLF> )HLSL"
    正文 = .hlsl 文件全部字节（文件末尾不加换行）。
  * 不预编译 .cso，不改 HLSL 内容，只在 C++ 侧做字符串搬运。

用法：
  python scripts/embed_shaders.py             # 生成物过期才重写 src/shaders/gen/*_src.h
  python scripts/embed_shaders.py --check     # 只校验，过期则退出码 1
  python scripts/embed_shaders.py --dump DIR  # 把 5 段字面量内容落盘（验收 diff 用）
"""
import os, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SHAD = os.path.join(ROOT, 'src', 'shaders')
GEN = os.path.join(SHAD, 'gen')
NAMES = ['floor', 'post', 'hold', 'sprite', 'sprite_inst']
CRLF = b'\r\n'
OPEN = b'R"HLSL('
CLOSE = b')HLSL"'


def content(stem):
    """D3DCompile 真正收到的字符串内容（不含 C++ 侧 raw string 定界符）。"""
    body = open(os.path.join(SHAD, stem + '.hlsl'), 'rb').read()
    assert not body.endswith(b'\n'), '%s.hlsl 末尾不应有换行（会改变字符串字节）' % stem
    return CRLF + body + CRLF


def literal(stem):
    return OPEN + content(stem) + CLOSE


def header_text(stem, lit):
    head = ('// 自动生成，请勿手改。源 = src/shaders/%s.hlsl，生成器 = scripts/embed_shaders.py\r\n'
            '// build.ps1 在编译前自动同步；改动 HLSL 只改 .hlsl，不要改本文件。\r\n' % stem)
    return head.encode('utf-8') + lit + CRLF


def main(argv):
    mode = 'sync'
    dump = None
    for i, a in enumerate(argv):
        if a == '--check':
            mode = 'check'
        elif a == '--dump':
            dump = argv[i + 1]

    os.makedirs(GEN, exist_ok=True)
    stale = []
    for stem in NAMES:
        lit = literal(stem)
        if dump:
            os.makedirs(dump, exist_ok=True)
            open(os.path.join(dump, stem + '.hlsl.txt'), 'wb').write(content(stem))
        out = os.path.join(GEN, stem + '_src.h')
        want = header_text(stem, lit)
        have = open(out, 'rb').read() if os.path.exists(out) else None
        if have != want:
            stale.append(stem)
            if mode == 'sync':
                open(out, 'wb').write(want)

    if mode == 'check':
        if stale:
            print('生成物过期：%s  -> 请运行 python scripts/embed_shaders.py' % ', '.join(stale))
            return 1
        print('shader 生成物与 .hlsl 一致（5/5）')
    else:
        print('shader 生成物同步完成（重写 %d 个：%s）' % (len(stale), ', '.join(stale) or '无'))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))

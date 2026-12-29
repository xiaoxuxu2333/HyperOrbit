#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""把 src/shaders/*.hlsl 原文包成 C++ raw string 头文件；并离线预编译 PostPS dxbc 内嵌。

设计约束（不可违反）：
  * D3DCompile 收到的字符串必须与拆分前逐字节相同 => 包裹格式固定为
        R"HLSL( <CRLF> <正文> <CRLF> )HLSL"
    正文 = .hlsl 文件全部字节（文件末尾不加换行）。
  * PostPS 预编译 dxbc：构建期 fxc /Od 离线编成字节数组写进 gen/post_ps_dxbc.h，
    运行时跳过 D3DCompile（启动不再现场编译这个 3166 行 PS）。dxbc 不落地、不按
    谱面/源码 hash 做运行时缓存，只是随二进制走的编译期产物。

用法：
  python scripts/embed_shaders.py             # 生成物过期才重写 src/shaders/gen/*_src.h / post_ps_dxbc.h
  python scripts/embed_shaders.py --check     # 只校验，过期则退出码 1
  python scripts/embed_shaders.py --dump DIR  # 把 5 段字面量内容落盘（验收 diff 用）
"""
import os, sys, re, glob, hashlib, subprocess, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SHAD = os.path.join(ROOT, 'src', 'shaders')
FILTERS = os.path.join(ROOT, 'src', 'filters')      # 滤镜代码块拆分后的落点（tools/split_post.py 写入）
GEN = os.path.join(SHAD, 'gen')
NAMES = ['floor', 'post', 'hold', 'sprite', 'sprite_inst']

# post.hlsl 里的滤镜块已拆到 src/filters/*.hlsl，用 `#include "..."` 原位引入。
# 展开后必须与拆分前逐字节相同 —— 所以这里做的是纯文本拼接，不加 #line、不加头注释。
INC_RE = re.compile(r'^\s*#include\s+"([^"]+)"\s*(?://.*)?$')
CRLF = b'\r\n'
OPEN = b'R"HLSL('
CLOSE = b')HLSL"'

# PostPS 预编译目标：入口 / target / 优化级别。
#   ⚠ 必须是 /Od：6.682 实测 /O3 会把同一帧改到 maxΔ108（fxc 非严格 IEEE 下做近似/重排），
#   像素基线（tests\render_hash.txt）与逐滤镜对拍立刻整体飘。改动这行前先跑 render_hash 门禁。
POST_PS_ENTRY = 'PostPS'
POST_PS_TARGET = 'ps_5_1'
POST_PS_OPTIM = '/Od'


def expand_text(path, _depth=0):
    """把 #include "x"（相对当前文件）递归展开成单一文本。

    纯文本替换：被引入文件的内容整段顶替那一行，其余行原样保留，
    因此 post.hlsl 拆分前后展开结果逐字节相同。
    """
    if _depth > 8:
        raise RuntimeError('include 递归过深: %s' % path)
    d = os.path.dirname(os.path.abspath(path))
    out = []
    for line in open(path, encoding='utf-8').read().split('\n'):
        m = INC_RE.match(line)
        if m:
            out.append(expand_text(os.path.normpath(os.path.join(d, m.group(1))), _depth + 1))
        else:
            out.append(line)
    return '\n'.join(out)


def post_body():
    """post.hlsl 展开 include 后的字节（= 拆分前的原文，逐字节等价）。"""
    body = expand_text(os.path.join(SHAD, 'post.hlsl')).encode('utf-8')
    assert not body.endswith(b'\n'), 'post.hlsl 末尾不应有换行（会改变字符串字节）'
    return body


def content(stem):
    """D3DCompile 真正收到的字符串内容（不含 C++ 侧 raw string 定界符）。"""
    if stem == 'post':
        return CRLF + post_body() + CRLF      # 滤镜块拆分后要展开 #include 才是完整代码
    body = open(os.path.join(SHAD, stem + '.hlsl'), 'rb').read()
    assert not body.endswith(b'\n'), '%s.hlsl 末尾不应有换行（会改变字符串字节）' % stem
    return CRLF + body + CRLF


def literal(stem):
    return OPEN + content(stem) + CLOSE


def header_text(stem, lit):
    head = ('// 自动生成，请勿手改。源 = src/shaders/%s.hlsl，生成器 = scripts/embed_shaders.py\r\n'
            '// build.ps1 在编译前自动同步；改动 HLSL 只改 .hlsl，不要改本文件。\r\n' % stem)
    return head.encode('utf-8') + lit + CRLF


def find_fxc():
    """定位 fxc.exe：env 覆盖优先，否则取 Windows Kits 10 bin 下版本号最高的 x64 副本。"""
    env = os.environ.get('HYPERORBIT_FXC')
    if env and os.path.exists(env):
        return env
    roots = [
        r'C:\Program Files (x86)\Windows Kits\10\bin',
        r'C:\Program Files\Windows Kits\10\bin',
    ]
    candidates = []
    for root in roots:
        candidates += glob.glob(os.path.join(root, '*', 'x64', 'fxc.exe'))
    if not candidates:
        return None
    def ver(p):
        v = os.path.basename(os.path.dirname(os.path.dirname(p)))
        return tuple(int(x) if x.isdigit() else 0 for x in v.split('.'))
    return sorted(candidates, key=ver)[-1]


def build_post_ps_dxbc():
    """fxc /Od 预编译 post.hlsl 的 PostPS，返回 dxbc 字节；fxc 缺失/失败抛异常。"""
    fxc = find_fxc()
    if not fxc:
        raise RuntimeError('未找到 fxc.exe（可设 HYPERORBIT_FXC 指定路径）')
    src = os.path.join(SHAD, 'post.hlsl')
    with tempfile.NamedTemporaryFile(suffix='.dxbc', delete=False) as tf:
        dxbc_path = tf.name
    try:
        proc = subprocess.run(
            [fxc, '/T', POST_PS_TARGET, '/E', POST_PS_ENTRY, POST_PS_OPTIM,
             '/I', SHAD, '/I', FILTERS,
             '/Fo', dxbc_path, src],
            capture_output=True, text=True)
        if proc.returncode != 0:
            raise RuntimeError('fxc 编译 PostPS 失败:\n' + proc.stderr + proc.stdout)
        return open(dxbc_path, 'rb').read()
    finally:
        if os.path.exists(dxbc_path):
            os.remove(dxbc_path)


def dxbc_header_text(dxbc, md5):
    lines = [
        '// 自动生成，请勿手改。源 = src/shaders/post.hlsl (%s, fxc %s 预编译 dxbc)。' % (POST_PS_ENTRY, POST_PS_OPTIM),
        '// src-md5: %s' % md5,
        '// optim: %s' % POST_PS_OPTIM,
        '#pragma once',
        'static const unsigned char POST_PS_DXBC[] = {',
    ]
    for i in range(0, len(dxbc), 16):
        lines.append('  ' + ','.join('0x%02x' % x for x in dxbc[i:i + 16]) + ',')
    lines.append('};')
    lines.append('static const unsigned int POST_PS_DXBC_SIZE = %d;' % len(dxbc))
    return ('\r\n'.join(lines) + '\r\n').encode('utf-8')


def dxbc_src_md5():
    # 用展开 include 后的正文求 hash：滤镜块被拆到 src/filters/*.hlsl 后，
    #   单看 post.hlsl 的字节不能反映子文件改动，必须算展开结果。
    return hashlib.md5(post_body()).hexdigest()


def dxbc_header_fresh(have, md5):
    if not have:
        return False
    # 优化级别也算进"新鲜度"：只比 src-md5 时，改 POST_PS_OPTIM 会被判成"没变"，
    #   于是 /O3 这个改法会静默地不生效（6.682 实测踩过）。
    want = {'src-md5': md5, 'optim': POST_PS_OPTIM}
    got = {}
    for line in have.decode('utf-8', 'replace').splitlines():
        if line.startswith('// src-md5:'):
            got['src-md5'] = line.split(':', 1)[1].strip()
        elif line.startswith('// optim:'):
            got['optim'] = line.split(':', 1)[1].strip()
    return got.get('src-md5') == want['src-md5'] and got.get('optim') == want['optim']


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

    # 1) 源码 raw string 包裹（5 段）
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

    # 2) PostPS 预编译 dxbc 内嵌头
    dxbc_out = os.path.join(GEN, 'post_ps_dxbc.h')
    md5 = dxbc_src_md5()
    have_dxbc = open(dxbc_out, 'rb').read() if os.path.exists(dxbc_out) else None
    if not dxbc_header_fresh(have_dxbc, md5):
        stale.append('post_ps_dxbc')
        if mode == 'sync':
            dxbc = build_post_ps_dxbc()
            open(dxbc_out, 'wb').write(dxbc_header_text(dxbc, md5))

    if mode == 'check':
        if stale:
            print('生成物过期：%s  -> 请运行 python scripts/embed_shaders.py' % ', '.join(stale))
            return 1
        print('shader 生成物与 .hlsl 一致（5/5 + post_ps_dxbc）')
    else:
        print('shader 生成物同步完成（重写 %d 个：%s）' % (len(stale), ', '.join(stale) or '无'))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))

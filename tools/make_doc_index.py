# -*- coding: utf-8 -*-
r"""生成 docs\目录索引.md：每份文档只列 H2 大节 + 行号 + 首句，做成一张可 grep 的导航表。

用途：新会话先读索引（约 30 KB）找大节位置，再定点 Read 正文；台账 1235 KB / 15000 行不要整读。
H3/H4 不收录（台账有 705 个 H3）——按 `6.xxx` 编号或关键词直接 grep 正文更快。
重生成：python tools\make_doc_index.py
"""
import os
import re
import io

ROOT = r'D:\HyperOrbit'
DOCS = os.path.join(ROOT, 'docs')
OUT = os.path.join(DOCS, '目录索引.md')
H2 = re.compile(r'^##\s+(.+?)\s*$')
H3 = re.compile(r'^###\s+(.+?)\s*$')
SKIP = {'目录索引.md'}
SUMMARY_MAX = 40
BIG = 300 * 1024  # 超过就不收 H3、也不写首句：台账 1235 KB / 705 个 H3，收进来只会把索引撑成第二个台账


def first_sentence(lines, i):
    for j in range(i + 1, min(i + 6, len(lines))):
        s = lines[j].strip()
        if not s or s.startswith('#') or s.startswith('|') or s.startswith('---'):
            continue
        s = re.sub(r'^[-*>]\s*', '', s)
        s = re.sub(r'`([^`]*)`', r'\1', s)
        return s[:SUMMARY_MAX] + ('…' if len(s) > SUMMARY_MAX else '')
    return ''


def main():
    docs = []
    total_h2 = 0
    for fn in sorted(os.listdir(DOCS)):
        if not fn.endswith('.md') or fn in SKIP:
            continue
        path = os.path.join(DOCS, fn)
        with io.open(path, encoding='utf-8') as f:
            lines = f.read().splitlines()
        h2 = []
        h3 = []
        big = os.path.getsize(path) >= BIG
        for n, ln in enumerate(lines, 1):
            m2 = H2.match(ln)
            if m2:
                h2.append((n, m2.group(1), '' if big else first_sentence(lines, n - 1)))
                continue
            if not big and H3.match(ln):
                h3.append((n, H3.match(ln).group(1)))
        total_h2 += len(h2)
        docs.append((fn, len(lines), os.path.getsize(path), h2, h3))

    out = ['# docs 目录索引（自动生成，勿手改）\n',
           '> 生成：`python tools\\make_doc_index.py`。只收 H2 大节；行号用 `Read <文件> offset=<行号>` 定点读。\n',
           '> H3/H4 不收录：台账 705 个 H3、工程记忆 73 节，直接按 `6.xxx` 编号或关键词 grep 正文比查索引快。\n',
           '\n## 文件清单\n',
           '| 文件 | 行数 | 大小 | H2 | H3 |',
           '|---|---:|---:|---:|---:|']
    for fn, nl, sz, h2, h3 in sorted(docs, key=lambda r: -r[2]):
        out.append('| [%s](%s) | %d | %.0f KB | %d | %d |' % (fn, fn, nl, sz / 1024, len(h2), len(h3)))
    out.append('\n共 %d 个文件、%d 个 H2 大节。\n' % (len(docs), total_h2))

    for fn, nl, sz, h2, h3 in sorted(docs, key=lambda r: -r[2]):
        out.append('\n---\n')
        out.append('\n## %s（%d 行 / %.0f KB / H2 %d / H3 %d）\n' % (fn, nl, sz / 1024, len(h2), len(h3)))
        h3_map = {}
        for n, t in h3:
            h3_map.setdefault(n, t)
        for n, title, body in h2:
            if body:
                out.append('- `L%d` **%s** —— %s' % (n, title, body))
            else:
                out.append('- `L%d` **%s**' % (n, title))
        if h3:
            out.append('')
            for n, t in h3:
                out.append('  - `L%d` %s' % (n, t))

    with io.open(OUT, 'w', encoding='utf-8', newline='\n') as f:
        f.write('\n'.join(out) + '\n')
    print('[ok] %s  %d 文件  %d H2  %.0f KB' % (OUT, len(docs), total_h2, os.path.getsize(OUT) / 1024))


if __name__ == '__main__':
    main()

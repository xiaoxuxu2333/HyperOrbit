#!/usr/bin/env python3
"""静态门禁：禁止重新引入人为硬上限（缓冲/贴图槽/描述符堆/粒子/弹字/视频分辨率）。"""
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "src"

FORBIDDEN = [
    (re.compile(r"\bMAX_INSTANCES_HARD\b"), "禁止重设实例缓冲硬上限 MAX_INSTANCES_HARD"),
    (re.compile(r"\bPOPUP_MAX_HARD\b"), "禁止重设弹字缓冲硬上限 POPUP_MAX_HARD"),
    (re.compile(r"\bMAX_DECO_TEXTURES\b"), "禁止重设装饰贴图槽硬上限 MAX_DECO_TEXTURES"),
    (re.compile(r"\bMAX_TEXT_TEXTURES\b"), "禁止重设文字纹理缓存硬上限 MAX_TEXT_TEXTURES"),
    (re.compile(r"\bkill_limit\b"), "禁止重设粒子数量引擎硬上限 kill_limit"),
    (re.compile(r"\bkMaxSpawnPerFrame\b"), "禁止重设每帧弹字硬上限 kMaxSpawnPerFrame"),
    (re.compile(r"constexpr\s+UINT\s+kMaxDim\s*=\s*1920"), "禁止重设背景视频分辨率硬上限 kMaxDim=1920"),
]

EXTS = {".h", ".hpp", ".cpp", ".inl"}


def main() -> int:
    violations: list[str] = []
    for p in sorted(SRC.rglob("*")):
        if not p.is_file() or p.suffix.lower() not in EXTS:
            continue
        rel = p.relative_to(ROOT).as_posix()
        if rel.startswith("src/shaders/gen/") or rel.startswith("src/shaders/gen_filters/"):
            continue
        text = p.read_text(encoding="utf-8", errors="replace")
        for lineno, line in enumerate(text.splitlines(), 1):
            for pat, msg in FORBIDDEN:
                if pat.search(line):
                    violations.append(f"{rel}:{lineno}: {msg} -> {line.strip()}")
    if violations:
        print("FAIL: 检测到被禁止的人为硬上限:", file=sys.stderr)
        for v in violations:
            print("  " + v, file=sys.stderr)
        return 1
    print("OK: 无硬上限门禁通过")
    return 0


if __name__ == "__main__":
    sys.exit(main())

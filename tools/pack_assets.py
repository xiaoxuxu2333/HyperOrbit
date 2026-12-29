#!/usr/bin/env python3
"""把「引擎内置必需」的素材与最小 ffmpeg 打成单个 assets.pak，供构建期以 RCDATA 嵌入 exe。

清单来源（自动，避免与代码脱节）：
  1) src/systems/render/renderer_parts/textures.inl 里 files[BS_COUNT] 数组的 L"..." 条目
     （"x.png" → sprites/x.png；"..\\textures\\y.png" → textures/y.png；"..\\sprites\\y.png" → sprites/y.png）
  2) src/systems/render/renderer_parts/textures.inl 里 assets\\textures\\<name> 的过滤贴图（cfp_*.png / CameraFilterPack_*.png / *_mips.dds）
  3) assets/hitsounds/*.wav 全量
  4) assets/lang/Translations.json
  5) build/ffmpeg_min.exe（若存在）→ tools/ffmpeg.exe

输出：build/pak/assets.pak
格式：
  magic  "HORBPAK2" (8B)
  u64    hash64 (sha256 前 8 字节，供运行时 O(1) 定目录名)
  u32    count
  记录 * count : u16 name_len | name(utf8, '/') | u64 offset | u32 size
  data blob
"""
import hashlib
import os
import re
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "src")
ASSETS = os.path.join(ROOT, "assets")
OUT_DIR = os.path.join(ROOT, "build", "pak")
OUT = os.path.join(OUT_DIR, "assets.pak")


def read(path):
    with open(path, "r", encoding="utf-8", errors="replace") as f:
        return f.read()


def builtin_entries():
    text = read(os.path.join(SRC, "systems", "render", "renderer_parts", "textures.inl"))
    m = re.search(r"files\[BS_COUNT\]\s*=\s*\{(.*?)\n\s*\};", text, re.S)
    if not m:
        sys.exit("找不到 files[BS_COUNT] 数组")
    out = []
    for raw in re.findall(r'L"([^"]+\.png)"', m.group(1)):
        p = raw.replace("\\\\", "\\")
        low = p.lower()
        if low.startswith("..\\textures\\"):
            rel = "textures\\" + p[len("..\\textures\\"):]
        elif low.startswith("..\\sprites\\"):
            rel = "sprites\\" + p[len("..\\sprites\\"):]
        elif "\\" in p:
            rel = p
        else:
            rel = "sprites\\" + p
        out.append((rel.replace("\\", "/"), rel))
    return out


def filter_textures():
    text = read(os.path.join(SRC, "systems", "render", "renderer_parts", "textures.inl"))
    names = sorted(set(re.findall(r'L"textures\\\\([A-Za-z0-9_\-\. ]+\.(?:png|dds))"', text)))
    return [("textures/" + n, "textures\\" + n) for n in names]


def collect(strict_assets=True, need_tools=True):
    items = []  # (pak_name, disk_path)
    seen = set()
    missing = []

    def add(pak_name, disk_path):
        if pak_name in seen:
            return
        if not os.path.isfile(disk_path):
            missing.append(disk_path)
            return
        seen.add(pak_name)
        items.append((pak_name, disk_path))

    expect = 0
    for pak_name, rel in builtin_entries():
        expect += 1
        add(pak_name, os.path.join(ASSETS, rel.replace("\\", os.sep)))
    for pak_name, rel in filter_textures():
        expect += 1
        add(pak_name, os.path.join(ASSETS, rel.replace("\\", os.sep)))

    hs = os.path.join(ASSETS, "hitsounds")
    if os.path.isdir(hs):
        for n in sorted(os.listdir(hs)):
            if n.lower().endswith(".wav"):
                expect += 1
                add("hitsounds/" + n, os.path.join(hs, n))

    expect += 1
    add("lang/Translations.json", os.path.join(ASSETS, "lang", "Translations.json"))

    tools_missing = []
    for tool in ("ffmpeg", "ffprobe"):
        src = os.path.join(ROOT, "build", tool + "_min.exe")
        if os.path.isfile(src):
            add("tools/%s.exe" % tool, src)
        else:
            tools_missing.append(src)

    if missing:
        print("  [缺] 素材目录里少了 %d/%d 个必需文件（举例）：" % (len(missing), expect))
        for p in missing[:8]:
            print("        %s" % p)
        if strict_assets:
            raise SystemExit(
                "素材不完整，拒绝生成不完整的 assets.pak。\n"
                "  先跑  python tools\\extract_adofai_assets.py  （需要本机装有 ADOFAI）\n"
                "  只做无素材调试构建可加 --allow-partial；构建脚本对应 -NoEmbed。")
    if tools_missing and need_tools:
        for p in tools_missing:
            print("  [缺] %s" % p)
        raise SystemExit(
            "缺少最小 ffmpeg/ffprobe，exe 会没法解码 BGM、没法 --render。\n"
            "  先跑  pwsh tools\\build_ffmpeg.ps1  （首次约 5 分钟，产物落在 build\\ffmpeg_min.exe）\n"
            "  只做无嵌入调试构建可加 --no-tools；构建脚本对应 -NoEmbed。")

    return items


def write_pak(items):
    os.makedirs(OUT_DIR, exist_ok=True)
    blobs = []
    names = []
    h = hashlib.sha256()
    for name, path in items:
        with open(path, "rb") as f:
            data = f.read()
        nb = name.encode("utf-8")
        blobs.append(data)
        names.append(nb)
        h.update(nb)
        h.update(struct.pack("<Q", len(data)))
        h.update(data)

    hash64 = struct.unpack("<Q", h.digest()[:8])[0]
    header_len = 8 + 8 + 4 + sum(2 + len(nb) + 12 for nb in names)
    offset = header_len
    records = []
    for nb, data in zip(names, blobs):
        records.append((nb, offset, len(data)))
        offset += len(data)

    magic_hdr = b"HORBPAK2" + struct.pack("<Q", hash64)
    if os.path.isfile(OUT) and os.path.getsize(OUT) == offset:
        with open(OUT, "rb") as f:
            if f.read(16) == magic_hdr:
                return offset - header_len, False

    with open(OUT, "wb") as f:
        f.write(magic_hdr)
        f.write(struct.pack("<I", len(records)))
        for nb, off, size in records:
            f.write(struct.pack("<H", len(nb)))
            f.write(nb)
            f.write(struct.pack("<QI", off, size))
        for data in blobs:
            f.write(data)
    return offset - header_len, True


def main():
    strict_assets = "--allow-partial" not in sys.argv
    need_tools = "--no-tools" not in sys.argv
    items = collect(strict_assets=strict_assets, need_tools=need_tools)
    total, wrote = write_pak(items)
    if wrote:
        print("packed %d files, %d bytes data -> %s" % (len(items), total, OUT))
    else:
        print("assets.pak up-to-date (%d files, %d bytes data) -> %s" % (len(items), total, OUT))
    print("pak size: %.1f MB" % (os.path.getsize(OUT) / 1048576.0))
    if not strict_assets or not need_tools:
        print("  [warn] 本次为部分/无工具包：exe 将缺少对应内容")


if __name__ == "__main__":
    main()

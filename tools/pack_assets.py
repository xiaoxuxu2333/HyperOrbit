#!/usr/bin/env python3
"""把「引擎内置必需」的素材与最小 ffmpeg 打成单个 assets.pak，供构建期以 RCDATA 嵌入 exe。

清单来源（自动，避免与代码脱节）：
  1) src/renderer_parts/textures.inl 里 files[BS_COUNT] 数组的 L"..." 条目
     （"x.png" → sprites/x.png；"..\\textures\\y.png" → textures/y.png；"..\\sprites\\y.png" → sprites/y.png）
  2) src/renderer_parts/textures.inl 里 assets\\textures\\<name> 的过滤贴图（cfp_*.png / CameraFilterPack_*.png）
  3) assets/hitsounds/*.wav 全量
  4) assets/lang/Translations.json
  5) build/ffmpeg_min.exe（若存在）→ tools/ffmpeg.exe

输出：build/pak/assets.pak
格式：
  magic  "HORBPAK1" (8B)
  u32    count
  记录 * count : u16 name_len | name(utf8, '/') | u64 offset | u32 size
  data blob
"""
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
    text = read(os.path.join(SRC, "renderer_parts", "textures.inl"))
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
    text = read(os.path.join(SRC, "renderer_parts", "textures.inl"))
    names = sorted(set(re.findall(r"assets\\\\textures\\\\([A-Za-z0-9_\-\. ]+\.png)", text)))
    return [("textures/" + n, "textures\\" + n) for n in names]


def collect():
    items = []  # (pak_name, disk_path)
    seen = set()

    def add(pak_name, disk_path):
        if pak_name in seen:
            return
        if not os.path.isfile(disk_path):
            print("  [skip] 缺文件: %s" % disk_path)
            return
        seen.add(pak_name)
        items.append((pak_name, disk_path))

    for pak_name, rel in builtin_entries():
        add(pak_name, os.path.join(ASSETS, rel.replace("\\", os.sep)))
    for pak_name, rel in filter_textures():
        add(pak_name, os.path.join(ASSETS, rel.replace("\\", os.sep)))

    hs = os.path.join(ASSETS, "hitsounds")
    if os.path.isdir(hs):
        for n in sorted(os.listdir(hs)):
            if n.lower().endswith(".wav"):
                add("hitsounds/" + n, os.path.join(hs, n))

    add("lang/Translations.json", os.path.join(ASSETS, "lang", "Translations.json"))

    for tool in ("ffmpeg", "ffprobe"):
        src = os.path.join(ROOT, "build", tool + "_min.exe")
        if os.path.isfile(src):
            add("tools/%s.exe" % tool, src)
        else:
            print("  [warn] 未找到 build/%s_min.exe，本次不嵌 %s" % (tool, tool))

    return items


def write_pak(items):
    os.makedirs(OUT_DIR, exist_ok=True)
    blobs = []
    names = []
    for name, path in items:
        with open(path, "rb") as f:
            blobs.append(f.read())
        names.append(name.encode("utf-8"))

    header_len = 8 + 4 + sum(2 + len(nb) + 12 for nb in names)
    offset = header_len
    records = []
    for nb, data in zip(names, blobs):
        records.append((nb, offset, len(data)))
        offset += len(data)

    with open(OUT, "wb") as f:
        f.write(b"HORBPAK1")
        f.write(struct.pack("<I", len(records)))
        for nb, off, size in records:
            f.write(struct.pack("<H", len(nb)))
            f.write(nb)
            f.write(struct.pack("<QI", off, size))
        for data in blobs:
            f.write(data)
    return offset - header_len


def main():
    items = collect()
    total = write_pak(items)
    print("packed %d files, %d bytes data -> %s" % (len(items), total, OUT))
    print("pak size: %.1f MB" % (os.path.getsize(OUT) / 1048576.0))


if __name__ == "__main__":
    main()

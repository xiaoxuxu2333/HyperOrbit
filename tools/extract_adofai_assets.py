import json
import os
import re
import struct
import sys
from pathlib import Path

import UnityPy

GAME_ROOT = Path(r"D:\Program Files (x86)\Steam\steamapps\common\A Dance of Fire and Ice")
DATA_DIR = GAME_ROOT / "A Dance of Fire and Ice_Data"
BUNDLES_DIR = GAME_ROOT / "Bundles"

OUT_ROOT = Path(r"D:\HyperOrbit\assets")
SPRITES_DIR = OUT_ROOT / "sprites"
TEXTURES_DIR = OUT_ROOT / "textures"
MATERIALS_DIR = OUT_ROOT / "materials"

KEYWORDS = (
    "tile", "floor", "planet", "twirl", "rabbit", "snail", "speed",
    "camera", "pause", "neon", "gem", "glow", "trail", "swirl", "midspin", "hold"
)


def sanitize_name(name: str) -> str:
    s = re.sub(r'[<>:"/\\|?*\x00-\x1f]', "_", name or "unnamed").strip(" .")
    return s[:120] if s else "unnamed"


def unique_png_path(folder: Path, base_name: str, path_id: int, w: int, h: int, seen_dims: dict) -> Path:
    safe = sanitize_name(base_name)
    cand = folder / f"{safe}.png"
    key = str(cand).lower()
    if key not in seen_dims:
        seen_dims[key] = (w, h)
        return cand
    if seen_dims[key] == (w, h):
        # Same name and same dimensions -> overwrite or reuse
        return cand
    cand2 = folder / f"{safe}_{path_id}.png"
    seen_dims[str(cand2).lower()] = (w, h)
    return cand2


# 6.756：原版 CameraFilterPack_Drawing_Paper 等使用的纸贴图在 resources.assets 中为 DXT1 11 级 mip，
# 纸纹扭曲采样依赖其离线生成的 DXT1 mip 链（普通 CPU 2x2 盒式 mip 无法复现，台账 6.756）。
PAPER_MIP_DDS_NAMES = (
    "CameraFilterPack_Paper1",
    "CameraFilterPack_Paper2",
    "CameraFilterPack_Paper3",
    "CameraFilterPack_Paper4",
)


def _decode_bc1_level(raw: bytes, w: int, h: int):
    import numpy as np

    bw, bh = max(1, (w + 3) // 4), max(1, (h + 3) // 4)
    blocks = np.frombuffer(raw, dtype=np.uint8).reshape(bh, bw, 8)
    c0 = blocks[..., 0].astype(np.uint32) | (blocks[..., 1].astype(np.uint32) << 8)
    c1 = blocks[..., 2].astype(np.uint32) | (blocks[..., 3].astype(np.uint32) << 8)

    def rgb565(v):
        r = ((v >> 11) & 0x1F) * 255.0 / 31.0
        g = ((v >> 5) & 0x3F) * 255.0 / 63.0
        b = (v & 0x1F) * 255.0 / 31.0
        return np.stack([r, g, b], axis=-1)

    col0, col1 = rgb565(c0), rgb565(c1)
    pal = np.zeros((bh, bw, 4, 3), dtype=np.float32)
    pal[:, :, 0], pal[:, :, 1] = col0, col1
    gt = c0 > c1
    pal[gt, 2] = (2.0 * col0[gt] + col1[gt]) / 3.0
    pal[gt, 3] = (col0[gt] + 2.0 * col1[gt]) / 3.0
    pal[~gt, 2] = (col0[~gt] + col1[~gt]) / 2.0
    idx = np.zeros((bh, bw), dtype=np.uint32)
    for k in range(4):
        idx |= blocks[..., 4 + k].astype(np.uint32) << (8 * k)
    out = np.zeros((bh, bw, 16, 3), dtype=np.float32)
    for p in range(16):
        pi = (idx >> (2 * p)) & 3
        out[:, :, p, :] = np.take_along_axis(pal, pi[..., None, None], axis=2)[:, :, 0, :]
    out = out.reshape(bh, bw, 4, 4, 3).transpose(0, 2, 1, 3, 4).reshape(bh * 4, bw * 4, 3)
    return np.round(out[:h, :w]).astype(np.uint8)


def _read_raw_texture_mips(d, data_dir: Path) -> bytes:
    sd = getattr(d, "m_StreamData", None)
    size = int(d.m_CompleteImageSize)
    if sd is not None and int(getattr(sd, "size", 0)) > 0 and getattr(sd, "path", ""):
        res_file = data_dir / Path(sd.path).name
        with open(res_file, "rb") as f:
            f.seek(int(sd.offset))
            raw = f.read(size)
    else:
        raw = bytes(d.image_data)
    if len(raw) < size:
        raise RuntimeError(f"raw texture mip data short: got {len(raw)}, expected {size}")
    return raw[:size]


def build_paper_mips_dds(d, data_dir: Path) -> bytes:
    """将原版 DXT1 Texture2D 的全部离线 mip 链解码为未压缩 RGBA8，写入标准 DDS 头。

    保留 Unity 原始 bottom-up 行序（第 0 行在 v=0），与原版 GPU 纹理 UV 约定一致。
    """
    import numpy as np

    w, h, mips = int(d.m_Width), int(d.m_Height), int(d.m_MipCount)
    if int(d.m_TextureFormat) != 10 or w <= 0 or h <= 0 or mips <= 0:
        raise ValueError(f"unsupported paper texture format={d.m_TextureFormat} {w}x{h} mips={mips}")
    raw = _read_raw_texture_mips(d, data_dir)
    levels = []
    off = 0
    mw, mh = w, h
    for _ in range(mips):
        bw, bh = max(1, (mw + 3) // 4), max(1, (mh + 3) // 4)
        nbytes = bw * bh * 8
        rgb = _decode_bc1_level(raw[off:off + nbytes], mw, mh)
        alpha = np.full((mh, mw, 1), 255, dtype=np.uint8)
        rgba = np.concatenate([rgb, alpha], axis=2)
        levels.append(rgba.tobytes())
        off += nbytes
        mw, mh = max(1, mw // 2), max(1, mh // 2)

    # DDS_HEADER (124B) + "DDS " (4B)，ddspf 为 32bpp RGBA 字节序 (Rmask=0xFF -> R,G,B,A)
    DDSD_CAPS, DDSD_HEIGHT, DDSD_WIDTH, DDSD_PIXELFORMAT = 0x1, 0x2, 0x4, 0x1000
    DDSD_MIPMAPCOUNT = 0x20000
    flags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PIXELFORMAT | DDSD_MIPMAPCOUNT
    b = bytearray(b"DDS ")
    b += struct.pack("<I", 124)                 # dwSize
    b += struct.pack("<I", flags)               # dwFlags
    b += struct.pack("<I", h) + struct.pack("<I", w)
    b += struct.pack("<I", len(levels[0]))      # dwPitchOrLinearSize
    b += struct.pack("<I", 0)                   # dwDepth
    b += struct.pack("<I", mips)                # dwMipMapCount
    b += b"\x00" * 44                           # dwReserved1[11]
    b += struct.pack("<IIIIIIII", 32, 0x41, 0, 32, 0x000000FF, 0x0000FF00, 0x00FF0000, 0xFF000000)  # ddspf (32B)
    b += struct.pack("<IIIII", 0x1000, 0, 0, 0, 0)  # dwCaps..dwReserved2 (20B)
    assert len(b) == 128, len(b)
    return bytes(b) + b"".join(levels)


def export_paper_mip_dds_from_resources(data_dir: Path, textures_dir: Path) -> int:
    env = UnityPy.load(str(data_dir / "resources.assets"))
    done = set()
    written = 0
    for obj in env.objects:
        if obj.type.name != "Texture2D":
            continue
        d = obj.read()
        name = getattr(d, "m_Name", "") or ""
        if name in PAPER_MIP_DDS_NAMES and name not in done and int(d.m_TextureFormat) == 10:
            dds_bytes = build_paper_mips_dds(d, data_dir)
            out_p = textures_dir / f"{name}_mips.dds"
            if not out_p.exists() or out_p.read_bytes() != dds_bytes:
                out_p.write_bytes(dds_bytes)
                written += 1
            done.add(name)
    return len(done)


def main():
    SPRITES_DIR.mkdir(parents=True, exist_ok=True)
    TEXTURES_DIR.mkdir(parents=True, exist_ok=True)
    MATERIALS_DIR.mkdir(parents=True, exist_ok=True)

    asset_files = []
    if (DATA_DIR / "globalgamemanagers.assets").exists():
        asset_files.append(DATA_DIR / "globalgamemanagers.assets")
    asset_files.extend(sorted(DATA_DIR.glob("sharedassets*.assets")))
    if (DATA_DIR / "resources.assets").exists():
        asset_files.append(DATA_DIR / "resources.assets")
    if BUNDLES_DIR.exists():
        asset_files.extend(sorted(BUNDLES_DIR.glob("*.bundle")))

    print(f"Found {len(asset_files)} asset containers to scan.")

    seen_sprite_dims = {}
    seen_tex_dims = {}
    materials = []
    matched_gameplay = {"sprites": [], "textures": []}

    sprite_count = 0
    tex_count = 0
    mat_count = 0
    err_count = 0

    for idx, fpath in enumerate(asset_files, 1):
        print(f"[{idx}/{len(asset_files)}] Scanning {fpath.name} ...", flush=True)
        try:
            env = UnityPy.load(str(fpath))
        except Exception as e:
            print(f"  WARN: failed to load {fpath.name}: {e}")
            err_count += 1
            continue

        for obj in env.objects:
            tname = obj.type.name
            if tname not in ("Sprite", "Texture2D", "Material"):
                continue
            try:
                data = obj.read()
                name = getattr(data, "m_Name", "") or getattr(data, "name", "") or f"{tname}_{obj.path_id}"

                if tname == "Sprite":
                    img = data.image
                    if img and img.width > 0 and img.height > 0:
                        out_p = unique_png_path(SPRITES_DIR, name, obj.path_id, img.width, img.height, seen_sprite_dims)
                        if not out_p.exists():
                            img.save(str(out_p))
                            sprite_count += 1
                        low = name.lower()
                        if any(k in low for k in KEYWORDS):
                            matched_gameplay["sprites"].append({"name": name, "file": out_p.name, "w": img.width, "h": img.height})

                elif tname == "Texture2D":
                    img = data.image
                    if name in PAPER_MIP_DDS_NAMES and int(data.m_TextureFormat) == 10:
                        dds_bytes = build_paper_mips_dds(data, DATA_DIR)
                        dds_p = TEXTURES_DIR / f"{name}_mips.dds"
                        if not dds_p.exists() or dds_p.read_bytes() != dds_bytes:
                            dds_p.write_bytes(dds_bytes)
                    if img and img.width > 0 and img.height > 0:
                        out_p = unique_png_path(TEXTURES_DIR, name, obj.path_id, img.width, img.height, seen_tex_dims)
                        if not out_p.exists():
                            img.save(str(out_p))
                            tex_count += 1
                        low = name.lower()
                        if any(k in low for k in KEYWORDS):
                            matched_gameplay["textures"].append({"name": name, "file": out_p.name, "w": img.width, "h": img.height})

                elif tname == "Material":
                    shader_name = ""
                    try:
                        if hasattr(data, "m_Shader") and data.m_Shader:
                            sh = data.m_Shader.read()
                            shader_name = getattr(sh, "m_Name", "") or ""
                    except Exception:
                        pass

                    props = {"floats": {}, "colors": {}, "tex_slots": []}
                    sp = getattr(data, "m_SavedProperties", None)
                    if sp:
                        for k, v in getattr(sp, "m_Floats", []):
                            props["floats"][str(k)] = float(v)
                        for k, v in getattr(sp, "m_Colors", []):
                            props["colors"][str(k)] = [
                                round(float(getattr(v, "r", 0.0)), 4),
                                round(float(getattr(v, "g", 0.0)), 4),
                                round(float(getattr(v, "b", 0.0)), 4),
                                round(float(getattr(v, "a", 1.0)), 4),
                            ]
                        for k, v in getattr(sp, "m_TexEnvs", []):
                            tex_name = ""
                            try:
                                if getattr(v, "m_Texture", None):
                                    tex_name = getattr(v.m_Texture.read(), "m_Name", "")
                            except Exception:
                                pass
                            props["tex_slots"].append({"slot": str(k), "texture": tex_name})

                    materials.append({
                        "name": name,
                        "source": fpath.name,
                        "shader": shader_name,
                        "properties": props,
                    })
                    mat_count += 1

            except Exception:
                err_count += 1

    mat_index_path = MATERIALS_DIR / "materials_index.json"
    with open(mat_index_path, "w", encoding="utf-8") as f:
        json.dump(materials, f, ensure_ascii=False, indent=2)

    # Deduplicate matched_gameplay lists by (file)
    for k in ("sprites", "textures"):
        seen = set()
        uniq = []
        for item in matched_gameplay[k]:
            if item["file"] not in seen:
                seen.add(item["file"])
                uniq.append(item)
        matched_gameplay[k] = sorted(uniq, key=lambda x: x["file"].lower())

    total_bytes = sum(p.stat().st_size for p in OUT_ROOT.rglob("*") if p.is_file())
    manifest = {
        "counts": {
            "sprites": sprite_count,
            "textures": tex_count,
            "materials": mat_count,
            "errors": err_count,
            "total_bytes": total_bytes,
        },
        "gameplay_matches": matched_gameplay,
    }
    manifest_path = OUT_ROOT / "manifest.json"
    with open(manifest_path, "w", encoding="utf-8") as f:
        json.dump(manifest, f, ensure_ascii=False, indent=2)

    print("\n=== Extraction Complete ===")
    print(f"Sprites:   {sprite_count}")
    print(f"Textures:  {tex_count}")
    print(f"Materials: {mat_count}")
    print(f"Errors:    {err_count}")
    print(f"Total MB:  {total_bytes / (1024 * 1024):.2f} MB")
    print(f"Matched gameplay sprites:  {len(matched_gameplay['sprites'])}")
    print(f"Matched gameplay textures: {len(matched_gameplay['textures'])}")
    print("Sample gameplay sprites:", [x["file"] for x in matched_gameplay["sprites"][:30]])


if __name__ == "__main__":
    main()

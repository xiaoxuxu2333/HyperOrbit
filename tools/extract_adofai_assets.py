import json
import os
import re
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

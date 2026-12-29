#!/usr/bin/env python3
"""
Extract the minimal sprites, textures, and hitsounds required by HyperOrbit
from a legally owned local installation of A Dance of Fire and Ice (ADOFAI).

Usage:
    python scripts/extract_assets.py
    python scripts/extract_assets.py --game-dir "D:\\Program Files (x86)\\Steam\\steamapps\\common\\A Dance of Fire and Ice"
"""

from __future__ import annotations

import argparse
import os
import re
import sys
from pathlib import Path

try:
    import UnityPy
except ImportError:
    print("Missing dependency: UnityPy. Install with: pip install UnityPy pillow", file=sys.stderr)
    sys.exit(1)

try:
    from PIL import Image, ImageDraw
except ImportError:
    print("Missing dependency: Pillow. Install with: pip install UnityPy pillow", file=sys.stderr)
    sys.exit(1)


SPRITE_TARGETS = {
    "swirl_red": "swirl_red.png",
    "swirl_blue": "swirl_blue.png",
    "swirl_outline": "swirl_outline.png",
    "tile_rabbit_light_new0": "tile_rabbit_light_new0.png",
    "tile_snail_light_new0": "tile_snail_light_new0.png",
    "tile_multiplanet_three_more": "tile_multiplanet_three_more.png",
    "tile_multiplanet_two": "tile_multiplanet_two.png",
    "MoveCamera": "MoveCamera.png",
    "Pause": "Pause.png",
    "planet_0": "planet_0.png",
    "Planet_01": "planet_0.png",
    "white-ring": "white-ring.png",
    "midspinWhite": "midspinWhite.png",
    "tiles_editor_greyscale_midspin": "midspinWhite.png",
    "bottomglow_E2": "bottomglow_E2.png",
    "Checkpoint": "Checkpoint.png",
    "Multitap": "Multitap.png",
    "Hold": "Hold.png",
    "tile_unlit": "tile_unlit.png",
    "outline_diamond": "outline_diamond.png",
    "bg_square": "bg_square.png",
    "distance_bg_square_small": "bg_square.png",
    "tiles_portal_cap_slight_glow": "tiles_portal_cap_slight_glow.png",
    "tiles_portal_circle_new_outer": "tiles_portal_circle_new_outer.png",
}

TEXTURE_TARGETS = {
    "tile_texture_2020_cracks_tiled_2048": "tile_texture_2020_cracks_tiled_2048.png",
    "perlin": "perlin.png",
    "light_white": "light_white.png",
    "glow": "glow.png",
    "CameraFilterPack_TV_Noise3": "cfp_tv_noise3.png",
}

HITSOUND_NAMES = {
    "Hat", "Kick", "Shaker", "Sizzle", "Chuck", "ShakerLoud", "Hammer",
    "KickChroma", "SnareAcoustic2", "Sidestick", "Stick", "ReverbClack", "Squareshot",
    "PowerDown", "PowerUp", "KickHouse", "KickRupture", "HatHouse", "SnareHouse",
    "SnareVapor", "ClapHit", "ClapHitEcho", "ReverbClap", "FireTile", "IceTile",
    "VehiclePositive", "VehicleNegative",
}

EXTRA_SFX_NAMES = {
    "sndHeldbeatStartFuse",
    "sndHeldbeatLoopFuse",
    "sndHeldbeatEndFuse",
    "sndHeldbeatMidFuse",
    "sndHeldbeatMidSingSing",
    "sndCymbalCrash",
    "sndPlanetPreExplosion",
    "sndPlanetExplosion",
}


def find_adofai_dir() -> Path | None:
    candidates: list[Path] = []

    if sys.platform == "win32":
        try:
            import winreg

            with winreg.OpenKey(winreg.HKEY_CURRENT_USER, r"Software\Valve\Steam") as key:
                steam_path, _ = winreg.QueryValueEx(key, "SteamPath")
                sp = Path(steam_path)
                candidates.append(sp / "steamapps" / "common" / "A Dance of Fire and Ice")
                vdf = sp / "steamapps" / "libraryfolders.vdf"
                if vdf.is_file():
                    text = vdf.read_text(encoding="utf-8", errors="ignore")
                    for m in re.finditer(r'"path"\s+"([^"]+)"', text):
                        lib = Path(m.group(1).replace("\\\\", "\\"))
                        candidates.append(lib / "steamapps" / "common" / "A Dance of Fire and Ice")
        except OSError:
            pass

        for root in (
            r"C:\Program Files (x86)\Steam",
            r"D:\Program Files (x86)\Steam",
            r"D:\SteamLibrary",
            r"E:\SteamLibrary",
            r"F:\SteamLibrary",
        ):
            candidates.append(Path(root) / "steamapps" / "common" / "A Dance of Fire and Ice")

    for cand in candidates:
        if (cand / "A Dance of Fire and Ice_Data").is_dir():
            return cand
    return None


def generate_helper_pngs(sprites_dir: Path, textures_dir: Path) -> None:
    sq = Image.new("RGBA", (2, 2), (255, 255, 255, 255))
    sq.save(textures_dir / "square_white_2px.png")

    size = 128
    disc = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    draw = ImageDraw.Draw(disc)
    draw.ellipse((4, 4, size - 5, size - 5), fill=(255, 255, 255, 255))
    disc.save(sprites_dir / "planet_disc.png")

    # Shaded planet sprites matching HyperOrbit's built-in palette (0.70 shading)
    for fname, rgb in (
        ("planet_red_shaded.png", (179, 28, 28)),
        ("planet_blue_shaded.png", (28, 70, 179)),
    ):
        im = Image.new("RGBA", (size, size), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        d.ellipse((4, 4, size - 5, size - 5), fill=(rgb[0], rgb[1], rgb[2], 255))
        im.save(sprites_dir / fname)


def decode_audioclip_wav(data, data_dir: Path) -> bytes | None:
    try:
        samples = getattr(data, "samples", None)
        if samples:
            return next(iter(samples.values()))
    except Exception:
        pass

    raw: bytes | None = None
    if getattr(data, "m_AudioData", None):
        raw = bytes(data.m_AudioData)
    elif getattr(data, "m_Resource", None):
        res = data.m_Resource
        src = data_dir / Path(res.m_Source).name
        if src.is_file():
            with src.open("rb") as f:
                f.seek(res.m_Offset)
                raw = f.read(res.m_Size)
    if not raw:
        return None

    import fmod_toolkit  # noqa: F401 - initializes pyfmodex DLL path
    import pyfmodex

    sys_inst, lock = fmod_toolkit.fmod.get_pyfmodex_system_instance(2, pyfmodex.flags.INIT_FLAGS.NORMAL)
    with lock:
        snd = sys_inst.create_sound(
            raw,
            pyfmodex.flags.MODE.OPENMEMORY | pyfmodex.flags.MODE.CREATESAMPLE,
            exinfo=pyfmodex.structure_declarations.CREATESOUNDEXINFO(length=len(raw)),
        )
        try:
            wavs = fmod_toolkit.fmod.sound_to_wav(snd, getattr(data, "m_Name", "clip"), True)
        finally:
            snd.release()
    return next(iter(wavs.values())) if wavs else None


def main() -> int:
    parser = argparse.ArgumentParser(description="Extract HyperOrbit assets from local ADOFAI installation.")
    parser.add_argument("--game-dir", type=Path, default=None, help="Path to 'A Dance of Fire and Ice' directory")
    parser.add_argument(
        "--out",
        type=Path,
        default=Path(__file__).resolve().parent.parent / "assets",
        help="Output assets directory (default: <repo>/assets)",
    )
    args = parser.parse_args()

    game_dir = args.game_dir or find_adofai_dir()
    if not game_dir or not (game_dir / "A Dance of Fire and Ice_Data").is_dir():
        print(
            "Could not locate 'A Dance of Fire and Ice_Data'.\n"
            "Pass --game-dir \"<path to A Dance of Fire and Ice>\" explicitly.",
            file=sys.stderr,
        )
        return 1

    data_dir = game_dir / "A Dance of Fire and Ice_Data"
    sprites_dir = args.out / "sprites"
    textures_dir = args.out / "textures"
    hitsounds_dir = args.out / "hitsounds"
    for d in (sprites_dir, textures_dir, hitsounds_dir):
        d.mkdir(parents=True, exist_ok=True)

    asset_files: list[Path] = []
    for name in ("resources.assets", "globalgamemanagers.assets"):
        p = data_dir / name
        if p.is_file():
            asset_files.append(p)
    asset_files.extend(sorted(data_dir.glob("sharedassets*.assets")))

    extracted_sprites: set[str] = set()
    extracted_textures: set[str] = set()
    extracted_hitsounds: set[str] = set()
    extracted_extra_sfx: set[str] = set()
    sprite_out_names = set(SPRITE_TARGETS.values())

    print(f"Scanning {len(asset_files)} Unity asset files in: {data_dir}")
    for af in asset_files:
        if (
            len(extracted_sprites) == len(sprite_out_names)
            and len(extracted_textures) == len(TEXTURE_TARGETS)
            and len(extracted_hitsounds) == len(HITSOUND_NAMES)
            and len(extracted_extra_sfx) == len(EXTRA_SFX_NAMES)
        ):
            break

        env = UnityPy.load(str(af))
        for obj in env.objects:
            tname = obj.type.name
            if tname == "Sprite":
                data = obj.read()
                name = getattr(data, "m_Name", None) or getattr(data, "name", "")
                out_name = SPRITE_TARGETS.get(name)
                if out_name and out_name not in extracted_sprites:
                    img = data.image
                    if img is not None:
                        img.save(sprites_dir / out_name)
                        extracted_sprites.add(out_name)
            elif tname == "Texture2D":
                data = obj.read()
                name = getattr(data, "m_Name", None) or getattr(data, "name", "")
                if name in TEXTURE_TARGETS and name not in extracted_textures:
                    img = data.image
                    if img is not None:
                        img.save(textures_dir / TEXTURE_TARGETS[name])
                        extracted_textures.add(name)
                elif name in SPRITE_TARGETS and SPRITE_TARGETS[name] not in extracted_sprites:
                    img = data.image
                    if img is not None:
                        out_name = SPRITE_TARGETS[name]
                        img.save(sprites_dir / out_name)
                        extracted_sprites.add(out_name)
            elif tname == "AudioClip":
                data = obj.read()
                name = getattr(data, "m_Name", None) or getattr(data, "name", "")
                hs_key = name[3:] if name.startswith("snd") and name[3:] in HITSOUND_NAMES else name
                if hs_key in HITSOUND_NAMES and hs_key not in extracted_hitsounds:
                    try:
                        wav_bytes = decode_audioclip_wav(data, data_dir)
                        if wav_bytes:
                            (hitsounds_dir / f"{hs_key}.wav").write_bytes(wav_bytes)
                            extracted_hitsounds.add(hs_key)
                    except Exception as exc:
                        print(f"  [Warn] Failed to decode hitsound {name}: {exc}", file=sys.stderr)
                elif name in EXTRA_SFX_NAMES and name not in extracted_extra_sfx:
                    try:
                        wav_bytes = decode_audioclip_wav(data, data_dir)
                        if wav_bytes:
                            (hitsounds_dir / f"{name}.wav").write_bytes(wav_bytes)
                            extracted_extra_sfx.add(name)
                    except Exception as exc:
                        print(f"  [Warn] Failed to decode extra sfx {name}: {exc}", file=sys.stderr)

    generate_helper_pngs(sprites_dir, textures_dir)

    print(
        f"Extracted: {len(extracted_sprites)}/{len(sprite_out_names)} sprites, "
        f"{len(extracted_textures)}/{len(TEXTURE_TARGETS)} textures, "
        f"{len(extracted_hitsounds)}/{len(HITSOUND_NAMES)} hitsounds, "
        f"{len(extracted_extra_sfx)}/{len(EXTRA_SFX_NAMES)} extra sfx (+4 generated helper PNGs)."
    )
    missing_sp = sorted(sprite_out_names - extracted_sprites)
    missing_tx = sorted(set(TEXTURE_TARGETS) - extracted_textures)
    missing_hs = sorted(HITSOUND_NAMES - extracted_hitsounds)
    missing_ex = sorted(EXTRA_SFX_NAMES - extracted_extra_sfx)
    if missing_sp:
        print("Missing sprites:", ", ".join(missing_sp))
    if missing_tx:
        print("Missing textures:", ", ".join(missing_tx))
    if missing_hs:
        print("Missing hitsounds:", ", ".join(missing_hs))
    if missing_ex:
        print("Missing extra sfx:", ", ".join(missing_ex))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

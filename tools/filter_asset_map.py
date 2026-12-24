# -*- coding: utf-8 -*-
r"""滤镜 ↔ shader 素材映射（6.569）。

背景：`temp\evidence\shaders` 里 454 个 dxbc 用的是一套缩写命名（gray / dith / tvart /
esob / gansi ...），和 `FilterType` 枚举名对不上，导致 `asm2hlsl.py` 只认得 70 支、
`gen_vs_post_audit.py` 只对得上 138/146。本表把缩写、Legacy 变体、多趟后缀统一起来。

用法：
  python tools\filter_asset_map.py            # 打印覆盖率与缺口
  python tools\filter_asset_map.py --json out.json
"""
import io, os, re, glob, json, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import gen_vs_post_audit as audit

# 缩写别名：枚举名（去掉 CameraFilterPack_ 前缀后的部分）→ 素材基名候选
# 依据：6.569 盘点时 `temp\evidence\shaders` / `temp\filter_batch\dxbc` 的实际文件名
ALIAS = {
    "Grayscale": ["gray"],
    "Invert": ["inver"],
    "Contrast": ["camerafilterpacklegacy_color_contrast"],
    "Posterize": ["tv_posterize", "camerafilterpacklegacy_tv_posterize"],
    "Aberration": ["aberration", "aberration_legacy"],
    "Blur": ["blur_blurry"],
    "Glitch": ["fx_glitch1", "glitch1"],
    "Fisheye": ["distortion_fisheye", "camerafilterpacklegacy_distortion_fisheye"],
    "Waves": ["wave"],
    "Pixelate": ["pixel_pixelisation"],
    "Grain": ["camerafilterpacklegacy_film_grain", "film_grain"],
    "BlurDither2x2": ["dith"],
    "BlurNoise": ["bnoise"],
    "TVArtefact": ["tvart"],
    "TVChromatical": ["chrom", "chroma", "chromatical2"],
    "TVDistorted": ["tvd"],
    "TVNoise": ["tvnoise", "tv_noise", "c_tvnoise", "noise_tv"],
    "DistortionDream2": ["distortiondream2", "dream2", "c_distortiondream2"],
    "DistortionDream": ["distortiondream", "c_distortiondream"],
    "DistortionFlag": ["distortionflag", "c_distortionflag"],
    "TVVhs": ["tvvhs", "c_tvvhs"],
    "FXGlitch2": ["glitch2"],
    "WideScreenH": ["widescreen_h", "wsh"],
    "WideScreenV": ["wsv"],
    "WideScreenHV": ["widescreen_h", "wsh"],
    "Vignette": ["vig_hv", "vig_circle", "vig_hole_a", "vig_hole_b"],
    "HueRotate": ["hue"],
    "NoiseTV3": ["noise_tv3"],
    "Glow": ["glowcolor", "glowplain"],
    "RadialBlur": ["blur_radial"],
    "RadialBlur16": ["blur_radial"],
    "PlanetMars": ["planetmars"],
    "BrightContrastSat": ["bright", "bcs"],
    "ColorsBrightness": ["bright", "bcs"],
    "MotionBlur": ["motion"],
    "BlurGaussian": ["blur_gaussianblur"],
    "Sharpen": ["sharpen_sharpen"],
    "Compression": ["tv_compressionfx"],
    "Neon": ["edge_neon", "grad_neon"],
    "LED": ["tv_led"],
    "Rain": ["atmosphere_rain", "atmosphere_rain_pro"],
    "EarthQuake": ["earthquake", "fx_earthquake"],
    "SuperComputer": ["aaa_super_computer"],
    "EdgeEdge": ["edge_edge_filter"],
    "Dissipation": ["diss", "distortion_dissipation"],
    "FullColors": ["colors_adjust_fullcolors", "q_colors_adjust_fullcolors"],
    "ElectricGradient": ["gradients_electricgradient"],
    "GradAnsi": ["gansi"],
    "GradDesert": ["gdes"],
    "GradFire": ["gfire"],
    "GradHue": ["ghue"],
    "GradStripe": ["gstripe"],
    "GradTech": ["gtech"],
    "EdgeBlackLine": ["ebl"],
    "EdgeGolden": ["egold"],
    "EdgeSobel": ["esob"],
    "EdgeSigmoid": ["esig"],
    "DrawingLaplacian": ["dlap"],
    "FX8bitsGb": ["f8gb", "f8"],
    "DrawingToon": ["dtoon"],
    "DrawingComics": ["dc", "drawing_enhancedcomics"],
    "DrawingLines": ["dl"],
    "FXGrid": ["fxg"],
    "FXScan": ["fxs"],
    "ColorsThreshold": ["colors_threshold", "q_colors_threshold"],
    "ColorsNewPosterize": ["colors_newposterize", "q_colors_newposterize"],
    "ColorRGBMul": ["color_rgb", "colors_adjust_colorrgb"],
    "FXMirrorFlag": ["fx_mirror"],
    "VisionTunnel": ["vig_tunnel"],
    "NightVision4": ["nightvision"],
    "TV50": ["tv"],
    "EyesVision1": ["eyesvision"],
    "EyesVision2": ["eyesvision"],
    "LightWaterOld": ["light_water"],
    "OldMovie2": ["tv_old"],
    "Static": ["cnoise"],
    "WideScreenCircle": ["vig_circle"],
    # 以下盘点时无任何候选，标为已知缺口
    "Sepia": [],
    "BlurHole": [],
    "Funk": [],
    "EightiesTV": [],
}

DIRS = ("temp/evidence/shaders", "temp/filter_batch/dxbc", "temp/evidence/asm_dxbc")


def norm(s):
    s = s.lower()
    s = re.sub(r"^(raw_|c_|q_)", "", s)
    s = re.sub(r"\.(dxbc|asm|bin)$", "", s)
    s = re.sub(r"camerafilterpacklegacy|camerafilterpack", "", s)
    s = re.sub(r"_(ps|vs)$", "", s)
    s = re.sub(r"(_p\d+|_\d+|_t|_\d+_d)$", "", s)
    return re.sub(r"[^a-z0-9]", "", s)


def collect():
    out = {}
    for d in DIRS:
        for p in glob.glob(os.path.join(ROOT, d, "*")):
            b = os.path.basename(p)
            if not re.search(r"\.(dxbc|asm)$", b):
                continue
            out.setdefault(norm(b), []).append(os.path.join(d, b))
    # MotionBlur 的 9 个未 trim 容器单独放在 temp\evidence\motion 里
    for p in glob.glob(os.path.join(ROOT, "temp/evidence/motion/*")):
        if re.search(r"\.(dxbc|asm)$", p):
            out.setdefault("motion", []).append(p)
    return out


def enum_names():
    return audit.parse_enum(os.path.join(ROOT, r"src\systems\track\chart.h"))[1:]


def build():
    pool = collect()
    res = {}
    for n in enum_names():
        keys = [norm(n)] + [norm(a) for a in ALIAS.get(n, [])]
        files = []
        for k in keys:
            files += pool.get(k, [])
        res[n] = sorted(set(files))
    return res


def main():
    res = build()
    have = {k: v for k, v in res.items() if v}
    miss = [k for k, v in res.items() if not v]
    print("枚举 %d 支；有素材 %d 支（%.1f%%）；无素材 %d 支" %
          (len(res), len(have), 100.0 * len(have) / len(res), len(miss)))
    if "--verbose" in sys.argv:
        for k, v in sorted(have.items()):
            print("  %-24s %d 文件" % (k, len(v)))
    print("无素材：", ", ".join(miss))
    if "--json" in sys.argv:
        out = os.path.join(ROOT, "temp", "audit", "filter_asset_map.json")
        os.makedirs(os.path.dirname(out), exist_ok=True)
        io.open(out, "w", encoding="utf-8").write(json.dumps(res, ensure_ascii=False, indent=1))
        print("写出", out)


if __name__ == "__main__":
    main()

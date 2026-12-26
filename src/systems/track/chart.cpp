#include "systems/track/chart.h"
#include "events/parse_temps.h"
#include "events/deco_temps.h"
#include "systems/time/time.h"
#include "localization.h"

#include "config.h"
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <sys/stat.h>
#include <unordered_map>

#ifndef _WIN32
#define _stat64 stat
#endif

namespace {

constexpr double PI = 3.14159265358979323846;

// 加载进度日志：统一 "[Load  1234 ms] " 前缀，走 stderr（无缓冲，重定向到文件也能实时看到）。
double load_now_ms() {
    using clock = std::chrono::steady_clock;
    static const clock::time_point t0 = clock::now();
    return std::chrono::duration<double, std::milli>(clock::now() - t0).count();
}

void load_log(const char* fmt, ...) {
    std::fprintf(stderr, "[Load %8.0f ms] ", load_now_ms());
    va_list ap;
    va_start(ap, fmt);
    std::vfprintf(stderr, fmt, ap);
    va_end(ap);
    std::fputc('\n', stderr);
    std::fflush(stderr);
}

#ifdef _WIN32
inline std::wstring utf8_to_wide(const std::string& s) {
    if (s.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (len <= 0) return {};
    std::wstring w(static_cast<size_t>(len - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w.data(), len);
    return w;
}

inline FILE* open_utf8(const std::string& path, const wchar_t* mode) {
    std::wstring wp = utf8_to_wide(path);
    return wp.empty() ? nullptr : _wfopen(wp.c_str(), mode);
}
#else
inline FILE* open_utf8(const std::string& path, const char* mode) {
    return std::fopen(path.c_str(), mode);
}
#endif

inline bool get_file_info(const std::string& path, uint64_t& size_out, uint64_t& mtime_out) {
    struct _stat64 st{};
#ifdef _WIN32
    std::wstring wp = utf8_to_wide(path);
    if (wp.empty() || _wstat64(wp.c_str(), &st) != 0) return false;
#else
    if (_stat64(path.c_str(), &st) != 0) return false;
#endif
    size_out = static_cast<uint64_t>(st.st_size);
    mtime_out = static_cast<uint64_t>(st.st_mtime);
    return true;
}



struct GradAlphaKey {
    double t;
    double a;
};

struct GradColorKey {
    double t;
    double r, g, b;
};

inline double integrate_alpha_keys(std::vector<GradAlphaKey>& keys) {
    if (keys.empty()) return -1.0;
    for (auto& k : keys) k.t = std::clamp(k.t, 0.0, 1.0);
    std::stable_sort(keys.begin(), keys.end(), [](const GradAlphaKey& x, const GradAlphaKey& y) { return x.t < y.t; });
    double sum = keys.front().a * keys.front().t;
    for (size_t i = 1; i < keys.size(); ++i) {
        sum += 0.5 * (keys[i - 1].a + keys[i].a) * (keys[i].t - keys[i - 1].t);
    }
    sum += keys.back().a * (1.0 - keys.back().t);
    return std::clamp(sum, 0.0, 1.0);
}

inline void integrate_color_keys(std::vector<GradColorKey>& keys, uint32_t& col_inout) {
    if (keys.empty()) return;
    for (auto& k : keys) k.t = std::clamp(k.t, 0.0, 1.0);
    std::stable_sort(keys.begin(), keys.end(), [](const GradColorKey& x, const GradColorKey& y) { return x.t < y.t; });
    double sr = keys.front().r * keys.front().t;
    double sg = keys.front().g * keys.front().t;
    double sb = keys.front().b * keys.front().t;
    for (size_t i = 1; i < keys.size(); ++i) {
        const double dt = keys[i].t - keys[i - 1].t;
        sr += 0.5 * (keys[i - 1].r + keys[i].r) * dt;
        sg += 0.5 * (keys[i - 1].g + keys[i].g) * dt;
        sb += 0.5 * (keys[i - 1].b + keys[i].b) * dt;
    }
    const double tail = 1.0 - keys.back().t;
    sr += keys.back().r * tail;
    sg += keys.back().g * tail;
    sb += keys.back().b * tail;
    uint32_t r8 = static_cast<uint32_t>(std::clamp<long>(std::lround(sr), 0, 255));
    uint32_t g8 = static_cast<uint32_t>(std::clamp<long>(std::lround(sg), 0, 255));
    uint32_t b8 = static_cast<uint32_t>(std::clamp<long>(std::lround(sb), 0, 255));
    col_inout = (col_inout & 0xFF000000u) | (b8 << 16) | (g8 << 8) | r8;
}

inline CamRelativeTo parse_rel_to(std::string_view s) {
    if (s == "Player") return CamRelativeTo::Player;
    if (s == "Tile") return CamRelativeTo::Tile;
    if (s == "Global") return CamRelativeTo::Global;
    if (s == "LastPosition") return CamRelativeTo::LastPosition;
    if (s == "LastPositionNoRotation") return CamRelativeTo::LastPositionNoRotation;
    return CamRelativeTo::Unset;
}

inline TrackStyle parse_track_style(std::string_view s) {
    if (s == "Neon") return TrackStyle::Neon;
    if (s == "NeonLight") return TrackStyle::NeonLight;
    if (s == "Basic") return TrackStyle::Basic;
    if (s == "Minimal") return TrackStyle::Minimal;
    if (s == "Gems") return TrackStyle::Gems;
    return TrackStyle::Standard;
}

// 原版 TrackColorType（scrFloor.ColorFloor 里那套枚举）
inline uint8_t parse_track_color_type(std::string_view s) {
    if (s == "Stripes") return 1;
    if (s == "Glow") return 2;
    if (s == "Blink") return 3;
    if (s == "Switch") return 4;
    if (s == "Rainbow") return 5;
    if (s == "Volume") return 6;
    return 0;
}

// 原版 TrackAnimationType / TrackAnimationType2（ffxFloorAppearPlus / ffxFloorDisappearPlus）
// 同名项合起来编号是因为两边共用 0=None，渲染时按 type_appear / type_disp 分开解释。
inline uint8_t parse_anim_type(std::string_view s) {
    if (s == "Assemble") return 1;
    if (s == "Assemble_Far") return 2;
    if (s == "Extend") return 3;
    if (s == "Grow") return 4;
    if (s == "Grow_Spin") return 5;
    if (s == "Fade") return 6;
    if (s == "Drop") return 7;
    if (s == "Rise") return 8;
    if (s == "Scatter") return 1;      // TrackAnimationType2 段
    if (s == "Scatter_Far") return 2;
    if (s == "Retract") return 3;
    if (s == "Shrink") return 4;
    if (s == "Shrink_Spin") return 5;
    return 0;
}

inline FilterType parse_filter_type(std::string_view s) {    auto has = [&](std::string_view sub) { return s.find(sub) != std::string_view::npos; };
    // TV 雪花在下面 Grain 的 has("Noise") 之前判掉，否则 Noise_TV_3 会被当成普通颗粒
    // 6.394：只认 *_3 这一支 —— 我方 NoiseTV3 的 shader 真值就是 CameraFilterPack_Noise_TV_3。
    //   此前 has("Noise_TV") 把 Noise_TV / Noise_TV_2 / TV_Noise 三支不同 shader 一并吞掉。
    if (has("Noise_TV_3") || has("Noise_TV3") || has("Noise_TV_2") || has("Noise_TV2")) return FilterType::NoiseTV3;
    // 6.394：这几个是各自独立的 shader，我方尚未实现 ⇒ 显式落 None，不再借 Grain / NoiseTV3 顶替。
    //   必须排在 Static / Grain 两行之前（那两行的 has("Noise") 会把它们吃掉）。
    //   ⚠ Color_Noise 故意不在此列：SUPERMIX floor=3 起它一直 enabled，摘掉会让 t=268 掉出 quick 基线
    //   （实测 MAE 0.0402 / max 4 / 233356 字节）。待 Color_Noise 的 shader 真值到手后单独实现再摘。
    if (has("TV_Noise") && !has("Noise_TV")) return FilterType::TVNoise;
    if (has("Noise_TV")) return FilterType::None;
    // 6.394：原版类名是 Color_GrayScale（大写 S），只认 "Grayscale" 会漏
    if (has("Grayscale") || has("GrayScale")) return FilterType::Grayscale;
    if (has("Sepia")) return FilterType::Sepia;
    if (has("Invert")) return FilterType::Invert;
    if (has("BrightContrastSaturation")) return FilterType::BrightContrastSat;
    // 6.398：CameraFilterPack_Colors_Brightness 是独立 shader（bright_1.asm：
    //   out = (B<1)? src*B : src+(B-1)），先于下面合并到 Contrast 的宽泛分支。
    if (has("Colors_Brightness") || has("ColorsBrightness")) return FilterType::ColorsBrightness;
    // 6.399：Colors_BleachBypass 也是独立 shader（bleach_ps.asm），先于下面把 BleachBypass 并进 Contrast 的那行。
    if (has("Colors_BleachBypass") || has("ColorsBleachBypass")) return FilterType::BleachBypass;
    if (has("Contrast") || has("Brightness") || has("BleachBypass")) return FilterType::Contrast;
    // 6.430：Colors_NewPosterize 必须先于下面宽泛的 Posterize 匹配（子串 Posterize 会抢）
    if (has("Colors_NewPosterize")) return FilterType::ColorsNewPosterize;
    if (has("Posterize")) return FilterType::Posterize;
    // 6.406：TV_Chromatical 与 TV_Chromatical2 是两个不同 shader，先分流
    if (has("Chromatical2")) return FilterType::Aberration;
    if (has("TV_Chromatical")) return FilterType::TVChromatical;
    if (has("Aberration") || has("Chromatical")) return FilterType::Aberration;
    if (has("WideScreenHorizontal")) return FilterType::WideScreenH;
    if (has("WideScreenVertical")) return FilterType::WideScreenV;
    // BlurHole 是中心清晰孔洞模糊（CameraFilterPack_BlurHole_1.asm），不是暗角 Vignette
    if (has("BlurHole") || has("Tilt_Shift_Hole") || has("TiltShiftHole")) return FilterType::BlurHole;
    if (has("Blur_Tilt_Shift_V") || has("BlurTiltShift_V")) return FilterType::BlurHole;
    if (has("Blur_Tilt_Shift") || has("BlurTiltShift")) return FilterType::BlurHole;
    // UnityStandardAssets/ImageEffects/CameraMotionBlur：filterType=Reconstruction(2)，
    // OnRenderImage 走 motionBlurMaterial pass 2/3/4（velocity buffer + 24-tap），不是高斯。
    // 6.368：真值已取全（temp\evidence\shaders\motion\blob08_d.asm = pass4 全式，
    //   RenderDoc frame2317 draw35-40 给出 _VelocityScale/_Jitter/_MaxVelocity/_SoftZDistance），
    //   因此默认就走重建路径；旧的「MotionBlur → Blur 高斯」映射（radius=2·fI，边宽 2.21/4.20）作废。
    //   ⚠ 必须放在 has("Blur") 之前：名字里 "MotionBlur" 含 "Blur" 子串。
    if (has("MotionBlur")) return FilterType::MotionBlur;
    if (has("WideScreenCircle")) return FilterType::WideScreenCircle;
    if (has("WideScreenHV")) return FilterType::WideScreenHV;
    if (has("Vision_Tunnel")) return FilterType::VisionTunnel;
    // ---- 批量通用通道（6.526：最长前缀优先，避免被 Wave/Dream/Noise 等宽泛分支吃掉）----
    if (has("Distortion_Aspiration")) return FilterType::DistortionAspiration;
    if (has("Distortion_BlackHole")) return FilterType::DistortionBlackHole;
    if (has("Distortion_Water_Drop")) return FilterType::DistortionWaterDrop;
    if (has("Vision_AuraDistortion")) return FilterType::VisionAuraDistortion;
    if (has("Vision_Aura")) return FilterType::VisionAura;
    if (has("Vision_Crystal")) return FilterType::VisionCrystal;
    if (has("Vision_Drost")) return FilterType::VisionDrost;
    if (has("Vision_Plasma")) return FilterType::VisionPlasma;
    if (has("Vision_Warp2")) return FilterType::VisionWarp2;
    if (has("Vision_Warp")) return FilterType::VisionWarp;
    if (has("AAA_SuperHexagon")) return FilterType::AAASuperHexagon;
    if (has("Special_Bubble")) return FilterType::SpecialBubble;
    if (has("Retro_Loading")) return FilterType::RetroLoading;
    if (has("Color_Adjust_Levels")) return FilterType::ColorAdjustLevels;
    if (has("Color_Chromatic_Plus")) return FilterType::ColorChromaticPlus;
    if (has("Convert_Normal")) return FilterType::ConvertNormal;
    if (has("Distortion_ShockWaveManual")) return FilterType::DistortionShockWaveManual;
    if (has("TV_MovieNoise")) return FilterType::TVMovieNoise;
    if (has("Broken_Simple")) return FilterType::BrokenSimple;
    if (has("Broken_Spliter")) return FilterType::BrokenSpliter;
    if (has("FX_Psycho")) return FilterType::FXPsycho;
    if (has("Glitch_Mozaic")) return FilterType::GlitchMozaic;
    if (has("Blur_Regular")) return FilterType::BlurRegular;
    if (has("Light_Rainbow2")) return FilterType::LightRainbow2;
    if (has("Light_Rainbow")) return FilterType::LightRainbow;
    if (has("Pixelisation_Dot")) return FilterType::PixelisationDot;
    if (has("TV_Vintage")) return FilterType::TVVintage;
    if (has("Distortion_Noise")) return FilterType::DistortionNoise;
    if (has("Gradients_Rainbow")) return FilterType::GradientsRainbow;
    if (has("TV_VHS_Rewind")) return FilterType::TVVHSRewind;
    if (has("TV_ARCADE_3")) return FilterType::TVArcade3;
    if (has("Vision_Rainbow")) return FilterType::VisionRainbow;
    if (has("Vision_Psycho")) return FilterType::VisionPsycho;
    if (has("Blur_Bloom")) return FilterType::BlurBloom;
    if (has("Blur_DitherOffset")) return FilterType::BlurDitherOffset;
    if (has("Blur_Steam")) return FilterType::BlurSteam;
    if (has("TV_ARCADE_2")) return FilterType::TVArcade2;
    if (has("VHS_Tracking")) return FilterType::VHSTracking;
    if (has("Pixelisation_OilPaintHQ")) return FilterType::PixelisationOilPaintHQ;
    if (has("FX_Glitch3")) return FilterType::FXGlitch3;
    if (has("TV_Old_Movie") && !has("TV_Old_Movie_2")) return FilterType::TVOldMovie;
    if (has("Atmosphere_Rain_Pro")) return FilterType::AtmosphereRainPro;
    if (has("TV_ARCADE_Fast")) return FilterType::TVArcadeFast;
    if (has("Atmosphere_Snow_8bits")) return FilterType::AtmosphereSnow8bits;
    if (has("Oculus_NightVision1")) return FilterType::OculusNightVision1;
    if (has("Oculus_NightVision2")) return FilterType::OculusNightVision2;
    if (has("Oculus_NightVision3")) return FilterType::OculusNightVision3;
    if (has("Oculus_NightVision5")) return FilterType::OculusNightVision5;
    if (has("Oculus_ThermaVision")) return FilterType::OculusThermaVision;
    if (has("NightVision_4")) return FilterType::NightVision4;
    if (has("NightVisionFX")) return FilterType::NightVisionFX;
    // 6.584：谱面 filter 字段写枚举名 "NightVision"（Filter.NightVision → Oculus_NightVision1 组件）。
    //   必须排在 NightVision_4 / NightVisionFX / Oculus_NightVision1..5 之后，否则会把那几支吞掉。
    if (has("NightVision")) return FilterType::OculusNightVision1;
    if (has("Alien_Vision")) return FilterType::AlienVision;
    if (has("TV_50")) return FilterType::TV50;
    if (has("TV_Tiles")) return FilterType::TVTiles;
    if (has("TV_Vcr")) return FilterType::TVVcr;
    // 6.583：谱面 filter 字段写枚举名 "Weird3D"（Filter.Weird3D → TV_Video3D 组件）。
    if (has("TV_Video3D") || has("Weird3D")) return FilterType::TVVideo3D;
    if (has("FX_Ascii")) return FilterType::FXAscii;
    if (has("FX_DarkMatter")) return FilterType::FXDarkMatter;
    if (has("FX_DigitalMatrixDistortion")) return FilterType::FXDigitalMatrixDistortion;
    if (has("FX_DigitalMatrix")) return FilterType::FXDigitalMatrix;
    if (has("FX_Drunk2")) return FilterType::FXDrunk2;
    if (has("FX_Drunk")) return FilterType::FXDrunk;
    if (has("FX_Hexagon_Black")) return FilterType::FXHexagonBlack;
    if (has("FX_Hexagon")) return FilterType::FXHexagon;
    if (has("FX_Hypno")) return FilterType::FXHypno;
    if (has("FX_InverChromiLum")) return FilterType::FXInverChromiLum;
    if (has("FX_Plasma")) return FilterType::FXPlasma;
    if (has("FX_Screens")) return FilterType::FXScreens;
    // 6.582：谱面 `filter` 字段是真的 `Filter` 枚举名（ADofai 存档写的是 "SuperDot"，
//   不是 shader 名 "FX_superDot"）⇒ 必须同时认枚举名，否则整条事件解析成 None 被丢掉。
if (has("FX_superDot") || has("SuperDot")) return FilterType::FXSuperDot;
    if (has("FX_8bits") && !has("FX_8bits_gb")) return FilterType::FX8bits;
    if (has("Drawing_NewCellShading")) return FilterType::DrawingNewCellShading;
    if (has("Drawing_CellShading2")) return FilterType::DrawingCellShading2;
    if (has("Drawing_CellShading")) return FilterType::DrawingCellShading;
    if (has("Drawing_Crosshatch")) return FilterType::DrawingCrosshatch;
    if (has("Drawing_Curve")) return FilterType::DrawingCurve;
    if (has("Drawing_EnhancedComics")) return FilterType::DrawingEnhancedComics;
    if (has("Drawing_Manga_Flash_Color")) return FilterType::DrawingMangaFlashColor;
    if (has("Drawing_Manga_FlashWhite")) return FilterType::DrawingMangaFlashWhite;
    if (has("Drawing_Manga_Flash")) return FilterType::DrawingMangaFlash;
    if (has("Drawing_Manga_Color")) return FilterType::DrawingMangaColor;
    if (has("Drawing_Manga2")) return FilterType::DrawingManga2;
    if (has("Drawing_Manga3")) return FilterType::DrawingManga3;
    if (has("Drawing_Manga4")) return FilterType::DrawingManga4;
    if (has("Drawing_Manga5")) return FilterType::DrawingManga5;
    if (has("Drawing_Manga")) return FilterType::DrawingManga;
    // 6.584：谱面 filter 字段写枚举名 "WaterDrop"（Filter.WaterDrop → AAA_WaterDrop 组件）。
    if (has("AAA_WaterDrop") || has("WaterDrop")) return FilterType::AAAWaterDrop;
    if (has("Drawing_BluePrint")) return FilterType::DrawingBluePrint;
    if (has("Drawing_Paper3")) return FilterType::DrawingPaper3;
    if (has("Drawing_Paper2")) return FilterType::DrawingPaper2;
    if (has("Drawing_Paper")) return FilterType::DrawingPaper;
    if (has("EyesVision_2")) return FilterType::EyesVision2;
    if (has("EyesVision_1")) return FilterType::EyesVision1;
    if (has("OldFilm_Cutting2")) return FilterType::OldFilmCutting2;
    if (has("OldFilm_Cutting1")) return FilterType::OldFilmCutting1;
    if (has("TV_BrokenGlass2")) return FilterType::TVBrokenGlass2;
    if (has("TV_BrokenGlass")) return FilterType::TVBrokenGlass;
    if (has("TV_Horror")) return FilterType::TVHorror;
    // 6.585：CameraFilterPack_TV_Vignetting（SetFilterAdvanced 写的是 shader 名）。
    //   组件 CameraFilterPack_TV_Vignetting.Start 里 Resources.Load("CameraFilterPack_TV_Vignetting1")，
    //   但我方资源清单（all_camerafilterpack.txt，337 条）里只有不带 1 的 `CameraFilterPack_TV_Vignetting`
    //   ⇒ 暗角遮罩贴图取到 null，原版真实效果取决于平台对未绑定纹理的返回值，不是可复刻真值。
    //   组件本身三处都有保护（Shader.Find 为 null 时直通 Blit；SetTexture 传 null 不抛；类存在不会 NRE），
    //   所以不是硬崩溃，而是「效果不可信」。⇒ 显式落 None，与 6.394 那两支同性质：不拿推测值冒充原版。
    if (has("TV_Vignetting")) return FilterType::None;
    if (has("Tunnel")) return FilterType::PolarScreen;
    if (has("Tilt_Shift")) return FilterType::Vignette;
    if (has("Blur_Radial_Fast")) return FilterType::RadialBlur;
    if (has("Blur_Radial")) return FilterType::RadialBlur16;
    // 6.354：Legacy Blur 家族是三个独立组件（scrVfxPlus.cs:122-138 分别绑 Blur_Blurry /
    //   Blur_Focus / Blur_GaussianBlur，各自 OnRenderImage 一趟），此前合并成一个 FilterType::Blur
    //   导致一支实现顶四支（原版 4.25/5.99/14.27 我方全 8.37）。三支的 shader 真值已反汇编：
    //   temp\evidence\shaders\blur_{blurry,gaussianblur,focus}_1.asm。名字逐个分流，Blur 只留给
    //   Blur_Blurry 与 Blur_Movie（后者另由 cp_movie 字段走精确路径）。
    if (has("Blur_GaussianBlur") || has("GaussianBlur")) return FilterType::BlurGaussian;
    if (has("Blur_Focus") || has("BlurFocus")) return FilterType::BlurFocus;
    // 6.356：Sharpen_Sharpen / TV_CompressionFX 此前一直落到 None（Top-20 特性表里的"缺失"两支）。
    //   sharpen_sharpen_1.asm / tv_compressionfx_1.asm 已反汇编，参数真值见台账 6.355/6.356。
    if (has("Sharpen")) return FilterType::Sharpen;
    if (has("Compression")) return FilterType::Compression;
    // 6.403：Blur_Dithering2x2 是独立 shader（dith_01.asm），必须排在通用 Blur 之前。
    if (has("Dithering2x2") || has("Blur_Dithering")) return FilterType::BlurDither2x2;
    // 6.404：Blur_Noise 也是独立 shader（bnoise_01.asm），字段与 Dithering2x2 同名。
    if (has("Blur_Noise") || has("BlurNoise")) return FilterType::BlurNoise;
if (has("Blur")) return FilterType::Blur;
    // CameraFilterPack/TV_ARCADE（CRT 桶形+扫描线）：名字里带 ARCADE / Arcade 的都走这里，
    // 与 VHS（Real_VHS / Old_Movie / Vintage）区分。SRC: scrVfxPlus.cs:122 把 Filter.Arcade 绑到
    // CameraFilterPackLegacy_TV_ARCADE，SetFilterAdvanced 里是 CameraFilterPack_TV_ARCADE，
    // 两者的 shader 公式相同（temp\evidence\shaders\arcade_1.asm）。
    if (has("ARCADE") || has("Arcade")) return FilterType::Arcade;
    if (has("PlanetMars")) return FilterType::PlanetMars;
    // CameraFilterPack_TV_Old_Movie_2（CameraFilterPack_TV_Old_Movie_2_1.asm）
    if (has("Old_Movie")) return FilterType::OldMovie2;
    // 6.416：TV_Old（tvo_01.asm）与 TV_Rgb（tvrgb_01.asm）—— 两支独立 shader。
    //   必须排在 Old_Movie / 通用 Rgb 分支之前：TV_Old 是 Old_Movie 的前缀子串。
    if (has("TV_Old") && !has("Old_Movie")) return FilterType::TVOld;
    if (has("TV_Rgb") || has("TVRgb")) return FilterType::TVRgb;
    // 6.417：Drawing_Laplacian（dlap_01.asm）
    if (has("Drawing_Laplacian")) return FilterType::DrawingLaplacian;
    // 6.420：FX_8bits_gb（f8gb_01.asm）
    // 6.583：谱面 filter 字段写枚举名 "Handheld"（Filter.Handheld → 就是这支组件），补枚举名分支。
    if (has("FX_8bits_gb") || has("Handheld")) return FilterType::FX8bitsGb;
    // 6.421：Drawing_Toon（dtoon_01.asm）
    if (has("Drawing_Toon")) return FilterType::DrawingToon;
    // 6.422：Drawing_Comics（dc_01.asm）
    if (has("Drawing_Comics")) return FilterType::DrawingComics;
    // 6.423：Drawing_Lines（dl_01.asm）
    if (has("Drawing_Lines")) return FilterType::DrawingLines;
    // 6.584：谱面 filter 字段写枚举名 "Drawing"（Filter.Drawing → CameraFilterPackLegacy_Drawing_Paper）。
    //   必须排在所有 Drawing_* 之后，否则 has("Drawing") 会把 Manga/Comics/Lines 等一并吞掉。
    if (has("Drawing")) return FilterType::DrawingPaper;
    // 6.425：FX_Grid（fxg_01.asm）
    if (has("FX_Grid")) return FilterType::FXGrid;
    // 6.426：FX_Scan（fxs_01.asm）
    if (has("FX_Scan")) return FilterType::FXScan;
    // 6.427：Colors_Threshold（q_Colors_Threshold_01.asm）
    if (has("Colors_Threshold")) return FilterType::ColorsThreshold;
    // 6.410：TV_VHS 必须排在 has("VHS") 之前（"CameraFilterPack_TV_VHS" 含 "VHS" 子串，
    //   否则整支被 Real_VHS 吃掉，现象是 on=0 但画面变亮 126.9）
    if (has("Distortion_Flag") || has("DistortionFlag")) return FilterType::DistortionFlag;
    if (has("TV_VHS") && !has("Rewind")) return FilterType::TVVhs;
    if (has("VHS") || has("Vintage")) return FilterType::VHS;
    // 6.405：TV_Artefact 是独立 shader（arto_01.asm），必须在通用 Artefact→Glitch 之前。
    if (has("TV_Artefact") || has("TVArtefact")) return FilterType::TVArtefact;
    // 6.408：FX_Glitch2 必须排在 has("Glitch") 之前（否则被 FX_Glitch1 吃掉）
    if (has("Glitch2")) return FilterType::FXGlitch2;
    if (has("Glitch") || has("Artefact") || has("Psycho")) return FilterType::Glitch;
    // 6.375：AAA_SuperComputer 从 Glitch 借用映射里摘出（全库 98 条事件全是 enabled=false，
    //   其中 31 条落在 Glitch 开着的时候 ⇒ 原实现把 Glitch 误关）。shader 名是 AAA_Super_Computer。
    if (has("SuperComputer") || has("Super_Computer")) return FilterType::SuperComputer;
    // 6.376：CameraFilterPack/Edge_Edge_filter（此前落 None）。与 Edge_Neon 是两支不同 shader：
    //   Edge_Neon 输出 Sobel 幅值替换原图，Edge_Edge_filter 是"中心 + amp·|∇|"的加性绿描边。
    if (has("Edge_Edge_filter")) return FilterType::EdgeEdge;
    // 6.415：Edge 四支各有独立 shader（ebl/egold/esob/esig_01.asm）。必须在
    //   `has("Edge_Neon") || has("Neon")` 之前判：Edge_BlackLine 等名字里没有 Neon，
    //   但顺序放在这里可避免未来 "Edge_*" 宽泛分支抢走。
    if (has("Edge_BlackLine") || has("EdgeBlackLine") || has("EdgeBlackline")) return FilterType::EdgeBlackLine;
    if (has("Edge_Golden") || has("EdgeGolden")) return FilterType::EdgeGolden;
    if (has("Edge_Sobel") || has("EdgeSobel")) return FilterType::EdgeSobel;
    if (has("Edge_Sigmoid") || has("EdgeSigmoid")) return FilterType::EdgeSigmoid;
    // 6.376：CameraFilterPack/Color_Switching（此前落 None）。6 路通道重排，模式来自 filter_Color。
    //   必须先于任何含 "Color" 的宽泛匹配，且不能与 Color_Adjust_FullColors / Colors_* 混淆。
    if (has("Color_Switching")) return FilterType::ColorSwitching;
    // 6.378：CameraFilterPack/Colors_RgbClamp（此前落 None）。8 个上下限链式钳制，不含通道运算。
    if (has("RgbClamp")) return FilterType::ColorsRgbClamp;
    // 6.379：CameraFilterPack/EXTRA_Rotation（此前落 None）。名字唯一，与 Edge_*/EXTRA_* 系列无前缀冲突。
    if (has("EXTRA_Rotation")) return FilterType::ExtraRotation;
    // 6.380-6.382：三个此前落 None 的 CameraFilterPack 原名直出（名字互不为前缀）
    if (has("Distortion_Dissipation")) return FilterType::Dissipation;
    if (has("Colors_Adjust_FullColors")) return FilterType::FullColors;
    // 6.431：Colors_Adjust_ColorRGB（colrgb.asm：src + (Red,Green,Blue) + Brightness）
    if (has("Colors_Adjust_ColorRGB")) return FilterType::ColorsAdjustColorRGB;
    // 6.433：Color_RGB —— 组件 Color.ColorRGB 乘到整帧上
    if (has("Color_RGB")) return FilterType::ColorRGBMul;
    // 6.434：FX_Mirror（无参数）
    if (has("FX_Mirror")) return FilterType::FXMirrorFlag;
    // 6.435：Colors_DarkColor —— 字段与 NewPosterize 同名，但公式完全不同
    if (has("Colors_DarkColor")) return FilterType::ColorsDarkColor;
    // 6.436/6.437
    if (has("Color_YUV")) return FilterType::ColorYUV;
    if (has("Colors_HSV")) return FilterType::ColorsHSV;
    // 6.438/6.439/6.440
    if (has("Distortion_Heat")) return FilterType::DistortionHeat;
    if (has("Film_ColorPerfection")) return FilterType::FilmColorPerfection;
    if (has("Distortion_BigFace")) return FilterType::DistortionBigFace;
    // 6.531：g8 缺失项（走 gen 批量通道）。注意 Twist_Square 必须排在 Twist 之前（子串关系）。
    if (has("Distortion_Twist_Square") || has("Twist_Square")) return FilterType::DistortionTwistSquare;
    if (has("Distortion_Twist") || has("Twist")) return FilterType::DistortionTwist;
    if (has("FlipScreen")) return FilterType::FlipScreen;
    if (has("Distortion_Lens")) return FilterType::DistortionLens;
    if (has("FX_Spot")) return FilterType::FXSpot;
    if (has("TV_Videoflip")) return FilterType::TVVideoflip;
    if (has("Distortion_Flush")) return FilterType::DistortionFlush;
    if (has("FX_Dot_Circle")) return FilterType::FXDotCircle;
    if (has("Fly_Vision")) return FilterType::FlyVision;
    // 6.449：FX_ZebraColor（shader CameraFilterPack/FX_ZebraColor，PS 1828 B）
    if (has("FX_ZebraColor") || has("ZebraColor") || has("Zebra")) return FilterType::FXZebraColor;
    if (has("Gradients_ElectricGradient")) return FilterType::ElectricGradient;
    // 6.394：原版类名是 Distortion_FishEye（大写 E），只认 "Fisheye" 会漏
    if (has("Fisheye") || has("FishEye")) return FilterType::Fisheye;
    // 6.393：CameraFilterPack_Light_Water2 从 Waves 里摘出（此前与 Wave/Dream/Flag/Distorted 共用一条
    //   映射 ⇒ 走 Waves 的形变，幅度只有原版 1/3）。shader 名 CameraFilterPack/Light_Water2。
    // 6.531：旧版 Light_Water（light_water_1.asm）是另一支 shader，必须先判 Light_Water2，
    //   否则 "Light_Water" 子串会把 2 一并吃掉。
    if (has("Light_Water2") || has("LightWater2") || has("LightWater")) return FilterType::LightWater;
    if (has("Light_Water")) return FilterType::LightWaterOld;
    // 6.407：TV_Distorted 是独立 shader（tvd_01.asm），不是 Legacy Waves
    // 6.409：Distortion_Dream 独立 shader（cd_01.asm）。必须排在 has("Dream") 那行之前，
    //   否则整支被 Waves 吃掉。Dream2 是另一支 shader（多 Speed 字段、两张贴图），单独走
    //   FilterType::DistortionDream2，同样排在它前面。
    if (has("Distortion_Dream2") || has("DistortionDream2")) return FilterType::DistortionDream2;
    if (has("Distortion_Dream") || has("DistortionDream")) return FilterType::DistortionDream;
    if (has("TV_Distorted")) return FilterType::TVDistorted;
    if (has("Wave") || has("Dream") || has("Flag") || has("Distorted")) return FilterType::Waves;
    if (has("Pixel")) return FilterType::Pixelate;
    if (has("Glow_Glow_Color")) return FilterType::GlowColor;
    if (has("Glow")) return FilterType::Glow;
    // 6.370：Static = CameraFilterPackLegacy_Noise_TV（不是 Film_Grain）。真值
    //   temp\evidence\shaders\noise_tv_leg_1.asm：
    //     uv2 = v0 + _TimeX*(10, 0.5)；out = _Value*(tex(uv2) - src) + src
    //   ⇒ _Value(=fI)=0 恒等、1 全雪花。必须排在 Grain 那行之前（那行把 Static 并进 Grain）。
    if (has("Static")) return FilterType::Static;
    // 6.402：Color_Noise 是独立 shader（colornoise_01.asm），必须排在下面把 Noise 并进 Grain 的那行之前。
    if (has("Color_Noise") || has("ColorNoise")) return FilterType::ColorNoise;
    if (has("Grain") || has("Noise") || has("Static")) return FilterType::Grain;
    if (has("HUE_Rotate")) return FilterType::HueRotate;
    if (has("Gradients_Therma")) return FilterType::GradTherma;
    if (has("Gradients_NeonGradient")) return FilterType::GradNeon;
    // 6.414：Gradients 族其余 6 支（各自独立 shader，见 chart.h 注释）
    if (has("Gradients_Ansi")) return FilterType::GradAnsi;
    if (has("Gradients_Desert")) return FilterType::GradDesert;
    if (has("Gradients_FireGradient") || has("Gradients_Fire")) return FilterType::GradFire;
    if (has("Gradients_Hue")) return FilterType::GradHue;
    if (has("Gradients_Stripe")) return FilterType::GradStripe;
    if (has("Gradients_Tech")) return FilterType::GradTech;
    // 6.357：Edge_Neon 必须在 Gradients_NeonGradient 之后判，否则渐变霓虹会被吃掉。
    //   edge_neon_1.asm 输出就是 Sobel 幅值（整屏只剩彩色边缘），组件 _EdgeWeight 实测恒 7.500
    //   （0/50/100 三点相同 ⇒ SetFilter 不写这个字段，只有开关生效）。
    if (has("Edge_Neon") || has("Neon")) return FilterType::Neon;
    // 6.358：CameraFilterPackLegacy_TV_LED（tv_led_1.asm）此前落到 None。组件字段
    //   {TimeX, Distortion(private), Size}；_Distortion 实测三点恒 1.000（shader 也未引用它），
    //   _Size = RoundToInt(5·fIntensity)（原版网格周期实测 0 整屏单格 / 2 px / 5 px）。
    if (has("TV_LED") || s == "LED") return FilterType::LED;
    // 6.362：CameraFilterPackLegacy_Blizzard（Top-20 里"完全缺失"的一支）。IL 已确认：
    //   第二贴图绑定名 _MainTex2（Resources.Load("CameraFilterPack_Blizzard1")），组件字段
    //   _Speed/_Size/_Fade 的 .ctor 默认都是 1.0000 且 SetFilter 不写 ⇒ 强度旋钮无效、
    //   恒满强度（台账 6.360 实测 I=0/50/100 三帧均值 150.21/150.07/149.87）。
    if (has("Blizzard")) return FilterType::Blizzard;
    // 6.364：CameraFilterPackLegacy_Atmosphere_Rain（Top-20 最后一支「完全缺失」）。
    //   必须在 Grain 那行（has("Grain")||has("Noise")||has("Static")）之后判 —— "Grain" 里含 "rain" 子串。
    //   IL：第二贴图绑定名是字面 "Texture2"（Resources.Load("CameraFilterPack_Atmosphere_Rain_FX")），
    //   组件字段 Fade/Intensity/DirectionX/Speed/Size/Distortion/StormFlashOnOff，SetFilter 只写 Intensity。
    // 6.394：Rainbow 系列（Gradients_Rainbow / Light_Rainbow / Light_Rainbow2 / Vision_Rainbow）
    //   是彩虹渐变，与雨无关，此前被 has("Rain") 全部吃成下雨 ⇒ 显式落 None。
    if (has("Rainbow")) return FilterType::None;
    if (has("Atmosphere_Rain") || s == "Rain" || has("Rain")) return FilterType::Rain;
    // 6.395：legacy 家族（CameraFilterPackLegacy_*）里谱面真实用到的两支。
    //   ffxSetFilterPlus.cs 里 `case Filter.Funk:` / `case Filter.EightiesTV:` 落在同一个空
    //   fallthrough 组（与 Invert/Arcade/Glitch/Neon/Handheld/NightVision/FiftiesTV 同组）
    //   ⇒ SetFilter 不给组件写任何字段，强度旋钮无效，只有开关。
    //   shader 也只读 _TimeX（TV_80 另读 _ScreenResolution.y），全部常量硬编码。
    if (has("Funk")) return FilterType::Funk;
    if (has("EightiesTV") || has("TV_80")) return FilterType::EightiesTV;
    // 6.576：legacy 同组的 FiftiesTV → CameraFilterPackLegacy_TV_50。
    //   谱面里 filter 字段就写 "FiftiesTV"（SetFilter 事件），组件名是 TV_50，两者不同源。
    if (has("FiftiesTV")) return FilterType::FiftiesTV;
    // 6.577：legacy "HexagonBlack" → CameraFilterPackLegacy_FX_Hexagon_Black。
    if (has("HexagonBlack")) return FilterType::HexagonBlack;
    // 6.579：legacy "OilPaint" → CameraFilterPackLegacy_Pixelisation_OilPaint。
    //   子串匹配，`Pixelisation_OilPaint` 也命中；`Deep_OilPaintHQ` 是另一支组件
    //   （CameraFilterPack_Pixelisation_DeepOilPaintHQ），不在此分支，故不冲突。
    if (has("OilPaint")) return FilterType::OilPaint;
    // 6.374：CameraFilterPack/FX_EarthQuake（eq_p1.asm）。名字独有，不与其它子串冲突。
    //   ⚠ 原版这条是 SetFilterAdvanced（ffxSetFilterAdvancedPlus）：filter 字段被
    //   Type.GetType(filterName + ", Assembly-CSharp-firstpass") 反射取类型，强度只走
    //   事件顶层 filter_X / filter_Y / filter_Speed 三个字段，intensity 完全不参与。
    //   我方面只有 intensity 一个旋钮 ⇒ 约定：intensity = filter_X/Y 的百分比
    //   （100 = 组件 .ctor 默认 0.008）。见台账 6.374。
    if (has("EarthQuake")) return FilterType::EarthQuake;
    return FilterType::None;
}

inline bool try_path_char_to_angle(char c, double& out_angle) {
    switch (c) {
        case 'R': out_angle = 0.0; return true;
        case 'p': out_angle = 15.0; return true;
        case 'J': out_angle = 30.0; return true;
        case 'E': out_angle = 45.0; return true;
        case 'T': out_angle = 60.0; return true;
        case 'o': out_angle = 75.0; return true;
        case 'U': out_angle = 90.0; return true;
        case 'q': out_angle = 105.0; return true;
        case 'G': out_angle = 120.0; return true;
        case 'Q': out_angle = 135.0; return true;
        case 'H': out_angle = 150.0; return true;
        case 'W': out_angle = 165.0; return true;
        case 'L': out_angle = 180.0; return true;
        case 'x': out_angle = 195.0; return true;
        case 'N': out_angle = 210.0; return true;
        case 'Z': out_angle = 225.0; return true;
        case 'F': out_angle = 240.0; return true;
        case 'V': out_angle = 255.0; return true;
        case 'D': out_angle = 270.0; return true;
        case 'Y': out_angle = 285.0; return true;
        case 'B': out_angle = 300.0; return true;
        case 'C': out_angle = 315.0; return true;
        case 'M': out_angle = 330.0; return true;
        case 'A': out_angle = 345.0; return true;
        case '!': out_angle = 999.0; return true;
        default: return false;
    }
}

inline double path_char_rel_delta(char c) {
    // SRC: ADOFAI\FloorHelper.cs:275-287 (MigratePathData)
    switch (c) {
        case '5': return 72.0;
        case '6': return -72.0;
        case '7': return 52.0;
        case '8': return -52.0;
        case '9': return -30.0;
        case 'h': return 120.0;
        case 'j': return -120.0;
        case 't': return 60.0;
        case 'y': return 300.0;
        default: return 0.0;
    }
}

struct FastScanner {
    FILE* fp = nullptr;
    std::vector<char> buf;
    size_t pos = 0;
    size_t len = 0;
    bool eof = false;
    // 进度日志用：file_size > 0 时每读满一块（默认 8MB）打一行百分比
    uint64_t file_size = 0;
    uint64_t bytes_read = 0;
    double t_first_ms = 0.0;

    explicit FastScanner(FILE* f, size_t buf_sz = 8 * 1024 * 1024) : fp(f), buf(buf_sz) {}

    inline bool refill() {
        pos = 0;
        len = std::fread(buf.data(), 1, buf.size(), fp);
        if (len == 0) {
            eof = true;
            return false;
        }
        if (file_size > 0) {
            const double now = load_now_ms();
            if (bytes_read == 0) t_first_ms = now;
            bytes_read += len;
            const double pct = 100.0 * static_cast<double>(bytes_read) / static_cast<double>(file_size);
            const double dt_ms = std::max(1e-3, now - t_first_ms);
            const double mb_s = (static_cast<double>(bytes_read) / 1048576.0) / (dt_ms / 1000.0);
            const double left_mb = static_cast<double>(file_size - std::min(bytes_read, file_size)) / 1048576.0;
            load_log("解析 JSON %6.2f%%  (%llu / %llu MB, %5.1f MB/s, 预计还需 %4.1f s)",
                     pct, static_cast<unsigned long long>(bytes_read / 1048576ull),
                     static_cast<unsigned long long>(file_size / 1048576ull), mb_s,
                     mb_s > 0.01 ? left_mb / mb_s : 0.0);
        }
        return true;
    }

    inline int peek() {
        if (pos >= len) {
            if (!refill()) return -1;
        }
        return static_cast<unsigned char>(buf[pos]);
    }

    inline int next() {
        if (pos >= len) {
            if (!refill()) return -1;
        }
        return static_cast<unsigned char>(buf[pos++]);
    }

    inline void skip_ws() {
        while (true) {
            int c = peek();
            if (c < 0) return;
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == ',') {
                pos++;
            } else {
                return;
            }
        }
    }

    inline void skip_ws_only() {
        while (true) {
            int c = peek();
            if (c < 0) return;
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                pos++;
            } else {
                return;
            }
        }
    }

    inline bool read_string(std::string& out) {
        out.clear();
        if (peek() != '"') return false;
        pos++;
        while (true) {
            int c = next();
            if (c < 0) return false;
            if (c == '"') return true;
            if (c == '\\') {
                int e = next();
                if (e < 0) return false;
                if (e == 'n') out.push_back('\n');
                else if (e == 'r') out.push_back('\r');
                else if (e == 't') out.push_back('\t');
                else out.push_back(static_cast<char>(e));
            } else {
                out.push_back(static_cast<char>(c));
            }
        }
    }

    inline double read_number() {
        skip_ws_only();
        char tmp[64];
        size_t n = 0;
        while (n < sizeof(tmp) - 1) {
            int c = peek();
            if ((c >= '0' && c <= '9') || c == '-' || c == '+' || c == '.' || c == 'e' || c == 'E') {
                tmp[n++] = static_cast<char>(c);
                pos++;
            } else {
                break;
            }
        }
        tmp[n] = '\0';
        if (n == 0) {
            if (peek() == 'n') skip_value();
            return 0.0;
        }
        return std::strtod(tmp, nullptr);
    }

    inline int64_t read_int() {
        skip_ws_only();
        int64_t sign = 1;
        int c = peek();
        if (c == '-') { sign = -1; pos++; }
        else if (c == '+') { pos++; }
        int64_t v = 0;
        while (true) {
            c = peek();
            if (c >= '0' && c <= '9') {
                v = v * 10 + (c - '0');
                pos++;
            } else {
                break;
            }
        }
        return sign * v;
    }

    inline bool read_bool() {
        skip_ws_only();
        int c = peek();
        if (c == '"') {
            std::string s;
            read_string(s);
            return (s == "Enabled" || s == "enabled" || s == "true" || s == "True");
        }
        bool val = (c == 't' || c == 'T');
        while (true) {
            c = peek();
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) pos++;
            else break;
        }
        return val;
    }

    inline bool read_tile_ref(int32_t& out_off, uint8_t& out_rel) {
        skip_ws_only();
        if (peek() != '[') { skip_value(); return false; }
        next();
        skip_ws();
        out_off = static_cast<int32_t>(read_int());
        skip_ws();
        out_rel = 0;
        if (peek() == '"') {
            std::string r;
            read_string(r);
            if (r == "Start") out_rel = 1;
            else if (r == "End") out_rel = 2;
        }
        while (peek() >= 0 && next() != ']');
        return true;
    }

    // 2026-12-12（6.159）：旧实现漏吃 null 之后的逗号 ⇒ "[null,700]" 里 skip_value 停在 ','
    //   于是 y 走到 read_number() 读 ',' 得 0，且把真正的 700 吞进 while(...!=']') 丢掉：
    //   结果 scale 变成 (默认,0)，整层装饰被判 scale≈0 直接丢弃（86.5 s 的背景云/文字/光斑全没了）。
    //   谱面 1253 条 MoveDecorations 里大量是这种半 null 写法（[null,x] / [x,null]），必须按元素吃逗号。
    inline void read_nullable_vec2(double& x, double& y, uint8_t& has_x, uint8_t& has_y) {
        skip_ws_only();
        if (peek() != '[') { skip_value(); return; }
        next();
        skip_ws();
        if (peek() == 'n') { skip_value(); has_x = 0; }
        else { x = read_number(); has_x = 1; }
        skip_ws();
        if (peek() == ',') { next(); skip_ws(); }
        if (peek() == 'n') { skip_value(); has_y = 0; }
        else if (peek() == ']') { has_y = 0; }
        else { y = read_number(); has_y = 1; }
        while (peek() >= 0 && next() != ']');
    }

    // Skips any JSON value (string, number, bool, null, array, object)
    inline void skip_value() {
        skip_ws_only();
        int c = peek();
        if (c < 0) return;
        if (c == '"') {
            std::string dummy;
            read_string(dummy);
        } else if (c == '{' || c == '[') {
            char open = static_cast<char>(c);
            char close = (open == '{') ? '}' : ']';
            pos++;
            int depth = 1;
            while (depth > 0) {
                int ch = next();
                if (ch < 0) break;
                if (ch == '"') {
                    while (true) {
                        int sc = next();
                        if (sc < 0 || sc == '"') break;
                        if (sc == '\\') next();
                    }
                } else if (ch == open) {
                    depth++;
                } else if (ch == close) {
                    depth--;
                }
            }
        } else {
            while (true) {
                int ch = peek();
                if (ch < 0 || ch == ',' || ch == '}' || ch == ']' || ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') break;
                pos++;
            }
        }
    }
};



// AnimateTrack 的枚举字段既可能写成字符串（"Fade"）也可能写成数字（6），两种都吃
inline uint8_t read_anim_type(FastScanner& sc, std::string& tmp) {
    if (sc.peek() == '"') {
        sc.read_string(tmp);
        return parse_anim_type(tmp);
    }
    return static_cast<uint8_t>(sc.read_int());
}







































































// 原版 HitSound 枚举 → 索引（我们只用来区分"有没有换击打音"，音色按索引映射）
// 原版 HitSound 枚举顺序（temp\evidence\adofai_src\HitSound.cs）
inline int hit_sound_index(const std::string& s) {
    static const char* kNames[] = {
        "Hat", "Kick", "Shaker", "Sizzle", "Chuck", "ShakerLoud", "None", "Hammer",
        "KickChroma", "SnareAcoustic2", "Sidestick", "Stick", "ReverbClack", "Squareshot",
        "PowerDown", "PowerUp", "KickHouse", "KickRupture", "HatHouse", "SnareHouse",
        "SnareVapor", "ClapHit", "ClapHitEcho", "ReverbClap", "FireTile", "IceTile",
        "VehiclePositive", "VehicleNegative",
    };
    for (int i = 0; i < static_cast<int>(sizeof(kNames) / sizeof(kNames[0])); ++i) {
        if (s == kNames[i]) return i;
    }
    return -1;
}
[[maybe_unused]] constexpr int HITSOUND_COUNT = 28;

inline uint8_t parse_floor_icon(const std::string& s) {
    if (s == "Checkpoint") return FI_CHECKPOINT;
    if (s == "Twirl") return FI_TWIRL;
    if (s == "Swirl") return FI_SWIRL;
    if (s == "SpeedUp" || s == "Rabbit") return FI_SPEED_UP;
    if (s == "DoubleRabbit") return FI_DOUBLE_SPEED_UP;
    if (s == "SpeedDown" || s == "Snail") return FI_SPEED_DOWN;
    if (s == "DoubleSnail") return FI_DOUBLE_SPEED_DOWN;
    if (s == "TwoPlanets" || s == "MultiPlanetTwo") return FI_TWO_PLANETS;
    if (s == "ThreePlanets" || s == "MultiPlanetThreeMore") return FI_THREE_PLANETS;
    if (s == "Camera") return FI_CAMERA;
    if (s == "Pause") return FI_PAUSE;
    if (s == "Hold") return FI_HOLD;
    if (s == "Multitap") return FI_MULTITAP;
    if (s == "Portal") return FI_PORTAL;
    return FI_OTHER;
}



inline bool has_tag_token(std::string_view tag_str, std::string_view target) {
    if (tag_str.empty() || target.empty()) return false;
    size_t i = 0;
    while (i < tag_str.size()) {
        while (i < tag_str.size() && (tag_str[i] == ' ' || tag_str[i] == '\t')) ++i;
        size_t j = i;
        while (j < tag_str.size() && tag_str[j] != ' ' && tag_str[j] != '\t') ++j;
        if (j > i && tag_str.substr(i, j - i) == target) return true;
        i = j;
    }
    return false;
}

} // namespace

void build_tile_blocks(Chart& c) {
    const size_t BS = size_t(1) << Chart::TILE_BLOCK_SHIFT;
    const size_t n = c.tiles.size();
    c.tile_blocks.clear();
    if (n == 0) return;
    const size_t nb = (n + BS - 1) / BS;
    c.tile_blocks.resize(nb);
    for (size_t b = 0; b < nb; ++b) {
        const size_t lo = b * BS;
        const size_t hi = (std::min)(n, lo + BS);
        float mnx = 3.0e38f, mny = 3.0e38f, mxx = -3.0e38f, mxy = -3.0e38f;
        for (size_t i = lo; i < hi; ++i) {
            const float x = static_cast<float>(c.tiles[i].x);
            const float y = static_cast<float>(c.tiles[i].y);
            if (x < mnx) mnx = x;
            if (x > mxx) mxx = x;
            if (y < mny) mny = y;
            if (y > mxy) mxy = y;
            if (c.tiles[i].hold_tiles > 0.0f) {
                const double rad = static_cast<double>(c.tiles[i].angle_deg) * (PI / 180.0);
                const float ex = x + c.tiles[i].hold_tiles * static_cast<float>(std::cos(rad));
                const float ey = y + c.tiles[i].hold_tiles * static_cast<float>(std::sin(rad));
                if (ex < mnx) mnx = ex;
                if (ex > mxx) mxx = ex;
                if (ey < mny) mny = ey;
                if (ey > mxy) mxy = ey;
            }
        }
        c.tile_blocks[b] = {mnx, mny, mxx, mxy};
    }

    // 二级包围盒（每 4096 砖一组），供渲染时两层级空间裁剪
    const size_t BS2_BLOCKS = size_t(1) << (Chart::TILE_BLOCK2_SHIFT - Chart::TILE_BLOCK_SHIFT);
    const size_t nb2 = (nb + BS2_BLOCKS - 1) / BS2_BLOCKS;
    c.tile_blocks2.resize(nb2);
    for (size_t b2 = 0; b2 < nb2; ++b2) {
        const size_t lo = b2 * BS2_BLOCKS;
        const size_t hi = (std::min)(nb, lo + BS2_BLOCKS);
        float mnx = 3.0e38f, mny = 3.0e38f, mxx = -3.0e38f, mxy = -3.0e38f;
        for (size_t b = lo; b < hi; ++b) {
            const Chart::TileBlock& t = c.tile_blocks[b];
            if (t.minx < mnx) mnx = t.minx;
            if (t.miny < mny) mny = t.miny;
            if (t.maxx > mxx) mxx = t.maxx;
            if (t.maxy > mxy) mxy = t.maxy;
        }
        c.tile_blocks2[b2] = {mnx, mny, mxx, mxy};
    }

    // 全谱包围盒 + 砖密度（砖数 / 平方世界单位），用于按可视面积自适应砖索引窗口
    float gmnx = 3.0e38f, gmny = 3.0e38f, gmxx = -3.0e38f, gmxy = -3.0e38f;
    for (const auto& b : c.tile_blocks) {
        if (b.minx < gmnx) gmnx = b.minx;
        if (b.miny < gmny) gmny = b.miny;
        if (b.maxx > gmxx) gmxx = b.maxx;
        if (b.maxy > gmxy) gmxy = b.maxy;
    }
    c.bbox_minx = gmnx;
    c.bbox_miny = gmny;
    c.bbox_maxx = gmxx;
    c.bbox_maxy = gmxy;
    const double area = static_cast<double>(gmxx - gmnx) * static_cast<double>(gmxy - gmny);
    c.tile_density = (area > 1e-6) ? (static_cast<double>(n) / area) : 1.0;
}



static void dump_bloom_events(const Chart& c) {
    if (!EngineConfig::get().dumpbloom) return;
    std::fprintf(stderr, "[BloomEv] count=%zu\n", c.bloom_events.size());
    for (size_t i = 0; i < c.bloom_events.size(); ++i) {
        const auto& b = c.bloom_events[i];
        if (b.t_ns >= static_cast<int64_t>(75.0e9) && b.t_ns <= static_cast<int64_t>(95.0e9))
            std::fprintf(stderr, "[BloomEv] %zu t=%.3f dur=%.3f int=%.2f thr=%.2f col=%08x en=%d\n",
                         i, static_cast<double>(b.t_ns) / 1e9, static_cast<double>(b.duration_ns) / 1e9,
                         static_cast<double>(b.intensity), static_cast<double>(b.threshold), b.color, static_cast<int>(b.enabled));
    }
}

// 只读 dump：HYPERORBIT_TIMEDUMP=<路径> 导出全砖到达时刻，用于与原版 floors[].entryTime 逐砖对表
static void dump_tile_times(const Chart& c) {
    const char* p = EngineConfig::get().raw("HYPERORBIT_TIMEDUMP");
    if (!p || !*p) return;
    FILE* f = std::fopen(p, "wb");
    if (!f) { std::fprintf(stderr, "[TD] 无法写 %s\n", p); return; }
    std::fprintf(f, "#i\tt_sec\tbpm\n");
    for (size_t i = 0; i < c.tiles.size(); ++i)
        std::fprintf(f, "%zu\t%.6f\t%.4f\n", i, static_cast<double>(c.tiles[i].t_ns) * 1e-9,
                     static_cast<double>(c.tiles[i].bpm));
    std::fclose(f);
    std::fprintf(stderr, "[TD] 已导出 %zu 砖 -> %s\n", c.tiles.size(), p);
}

// 6.483：把原版每块砖的 _UV2Offset 贴回来（探针 uvoffdump=1 的 `*_uvoff.txt`）。
//   约定：谱面同目录下的 `<chart>.uvoff`；格式 `F <i> seq=<s> off=x,y,z,w has=1`。
//   着色器取 .z/.w 当二维偏移（floormesh_ps L47 `movc r0.xy, ..., cb0[2].zwzz`）。
static void load_uv2off_sidecar(const std::string& chart_path, Chart& out) {
    const std::string p = chart_path + ".uvoff";
    std::FILE* f = std::fopen(p.c_str(), "rb");
    if (!f) return;
    out.uv2off.assign(out.tiles.size() * 2u, 0.0f);
    char line[512];
    int n = 0;
    while (std::fgets(line, sizeof line, f)) {
        int i = -1; float x = 0, y = 0, z = 0, w = 0;
        if (std::sscanf(line, "F %d seq=%*d off=%f,%f,%f,%f", &i, &x, &y, &z, &w) == 5
            || std::sscanf(line, "F %d off=%f,%f,%f,%f", &i, &x, &y, &z, &w) == 5) {
            if (i >= 0 && static_cast<size_t>(i) < out.tiles.size()) {
                const char* comp = std::getenv("HYPERORBIT_UVCOMP");
                const std::string c = comp ? comp : "zw";
                float a = z, b = w;
                if (c == "xy") { a = x; b = y; }
                else if (c == "zwf") { a = z; b = -w; }
                else if (c == "xyf") { a = x; b = -y; }
                else if (c == "xz") { a = x; b = z; }
                out.uv2off[static_cast<size_t>(i) * 2u] = a;
                out.uv2off[static_cast<size_t>(i) * 2u + 1u] = b;
                ++n;
            }
        }
    }
    std::fclose(f);
    load_log("uv2off sidecar: %d 砖相位取自 %s", n, p.c_str());
}

bool load_or_build_chart(const std::string& adofai_path, Chart& out) {
    auto t_start = std::chrono::high_resolution_clock::now();
    uint64_t src_size = 0, src_mtime = 0;
    if (!get_file_info(adofai_path, src_size, src_mtime)) {
        load_log("找不到谱面文件: %s", adofai_path.c_str());
        return false;
    }
    load_log("谱面: %s  (%.1f MB, mtime %llu)",
             adofai_path.c_str(), static_cast<double>(src_size) / 1048576.0,
             static_cast<unsigned long long>(src_mtime));

    // Extract directory
    size_t slash = adofai_path.find_last_of("/\\");
    out.settings.chart_dir = (slash != std::string::npos) ? adofai_path.substr(0, slash) : ".";

#ifdef _WIN32
    FILE* fp = open_utf8(adofai_path, L"rb");
#else
    FILE* fp = open_utf8(adofai_path, "rb");
#endif
    if (!fp) return false;

    FastScanner sc(fp);
    sc.file_size = src_size;   // 打开解析进度日志（每读满 8MB 打一行）
    // Skip UTF-8 BOM if present
    if (sc.peek() == 0xEF) {
        sc.next(); sc.next(); sc.next();
    }

    std::vector<double> raw_angles;
    raw_angles.reserve(1024);

    std::vector<int32_t> twirl_floors;
    std::vector<SetSpeedEv> setspeeds;
    std::vector<MultiPlanetEv> multiplanets;
    std::vector<PauseEv> pauses;
    std::vector<PauseEv> freeroams;
std::vector<HoldEv> holds;
    std::vector<PosTrackEv> postracks;
    std::vector<ColorTrackEv> colortracks;
    std::vector<HideEv> hides;
    std::vector<RawCamEv> raw_cams;
    std::vector<RawFlashEv> raw_flashes;
    std::vector<RawShakeEv> raw_shakes;
    std::vector<RawBgEv> raw_bgs;
    std::vector<RawSetParticleEv> raw_setparticles;
    std::vector<RawEmitParticleEv> raw_emitparticles;
    std::vector<RawBloomEv> raw_blooms;
    std::vector<RawFpsEv> raw_fps;   // HORB0033：SetFrameRate
    std::vector<RawScalePlanetEv> raw_scale_planets;
    std::vector<RawScaleRadiusEv> raw_scale_radii;
    std::vector<RawMoveTrackEv> raw_moves;
    std::vector<RawRecolorTrackEv> raw_recolors;
    std::vector<RawFilterEv> raw_filters;
    std::vector<RawScreenTileEv> raw_screen_tiles;
    std::vector<RawHallEv> raw_halls;
    std::vector<RawMoveDecoEv> raw_move_decos;
    std::vector<RawRepeatEv> raw_repeats;
    std::vector<RawAnimEv> raw_anims;
    std::vector<RawColorEv> raw_colors;
    // 2.9 新事件
    std::vector<RawScrollEv> raw_scrolls;
    std::vector<RawPlanetEaseEv> raw_planet_eases;
    std::vector<RawScaleMarginEv> raw_scale_margins;
    std::vector<RawCondEv> raw_conds;
    std::vector<RawInputEv> raw_inputs;
    std::vector<RawSoundEv> raw_sounds;
    std::vector<RawHoldSoundEv> raw_holdsounds;
    std::vector<RawDimEv> raw_dims;
    std::vector<RawTapEv> raw_taps;
    std::vector<RawIconEv> raw_icons;
    std::vector<RawHudTextEv> raw_hudtexts;

    std::vector<RawSetTextEv> raw_set_texts;

    std::vector<RawSetObjEv> raw_set_objects;

    std::vector<RawChk> raw_checks;
    std::unordered_map<std::string, int32_t> img_map;

    std::string key, val_str;
    sc.skip_ws();
    if (sc.next() != '{') {
        std::fclose(fp);
        return false;
    }

    while (true) {
        sc.skip_ws();
        int c = sc.peek();
        if (c < 0 || c == '}') break;
        if (c != '"') { sc.next(); continue; }
        sc.read_string(key);
        sc.skip_ws_only();
        if (sc.peek() == ':') sc.next();
        sc.skip_ws_only();

        if (key == "angleData") {
            if (sc.next() == '[') {
                while (true) {
                    sc.skip_ws();
                    int ch = sc.peek();
                    if (ch < 0 || ch == ']') { sc.next(); break; }
                    double a = sc.read_number();
                    raw_angles.push_back(a == 999.0 ? 999.0 : std::fmod(std::fmod(a, 360.0) + 360.0, 360.0));
                }
            }
        } else if (key == "pathData") {
            sc.read_string(val_str);
            if (raw_angles.empty()) {
                raw_angles.reserve(val_str.size());
                double prev_ang = 0.0;
                for (char ch : val_str) {
                    double ang = 0.0;
                    if (!try_path_char_to_angle(ch, ang)) {
                        ang = prev_ang + path_char_rel_delta(ch);
                    }
                    raw_angles.push_back(ang);
                    prev_ang = ang;
                }
            }
        } else if (key == "settings") {
            if (sc.next() == '{') {
                while (true) {
                    sc.skip_ws();
                    int ch = sc.peek();
                    if (ch < 0 || ch == '}') { sc.next(); break; }
                    if (ch != '"') { sc.next(); continue; }
                    sc.read_string(key);
                    sc.skip_ws_only();
                    if (sc.peek() == ':') sc.next();
                    sc.skip_ws_only();

                    if (key == "songFilename") sc.read_string(out.settings.song_filename);
                    else if (key == "volume") out.settings.song_volume = static_cast<float>(std::clamp(sc.read_number(), 0.0, 200.0) * 0.01);
                    else if (key == "pitch") out.settings.song_pitch = static_cast<float>(std::max(1e-4, sc.read_number()) * 0.01);
                    else if (key == "hitsoundVolume") out.settings.hitsound_volume = static_cast<float>(std::clamp(sc.read_number(), 0.0, 200.0) * 0.01);
                    // SRC: scrConductor.cs:409 `hitSound = levelData.hitsound`（关卡默认击打音）
                    else if (key == "hitsound") {
                        if (sc.peek() == '"') { sc.read_string(val_str); out.settings.default_hitsound = static_cast<int16_t>(hit_sound_index(val_str)); }
                        else { out.settings.default_hitsound = static_cast<int16_t>(sc.read_int()); }
                    }
                    else if (key == "separateCountdownTime") out.settings.separate_countdown_time = sc.read_bool();
                    else if (key == "bpm") out.settings.bpm = sc.read_number();
                    else if (key == "offset") out.settings.offset_ms = sc.read_number();
                    else if (key == "countdownTicks") out.settings.countdown_ticks = static_cast<int>(sc.read_int());
                    else if (key == "relativeTo") { sc.read_string(val_str); out.settings.cam_relative_to = parse_rel_to(val_str); }
                    else if (key == "legacyCamRelativeTo") out.settings.legacy_cam_relative_to = sc.read_bool();
                    // HORB0077：MiscSettings 的行星位移缓动初值（LevelData.cs:331-335 → scnGame.cs:304-306）
                    else if (key == "planetEase") { sc.read_string(val_str); out.settings.planet_ease = parse_ease(val_str); }
                    else if (key == "planetEaseParts") out.settings.planet_ease_parts = static_cast<int32_t>(std::llround(sc.read_number()));
                    else if (key == "planetEasePartBehavior") { sc.read_string(val_str); out.settings.planet_ease_behavior = (val_str == "Repeat") ? 1 : 0; }
                    // SRC: LevelData.cs:337-338 miscSettings 的两项（SetDefaultText 未触发前的标题色基准）
                    else if (key == "defaultTextColor") { sc.read_string(val_str); out.settings.hud_text_color = parse_hex_color(val_str.data(), val_str.size(), out.settings.hud_text_color); }
                    else if (key == "defaultTextShadowColor") { sc.read_string(val_str); out.settings.hud_text_shadow = parse_hex_color(val_str.data(), val_str.size(), out.settings.hud_text_shadow); }
                    // SRC: LevelData.cs:327 `floorIconOutlines => miscSettings.GetBool("floorIconOutlines")`
                    //   → scnGame.cs:319/645 `floor4.outline = tempOutline` → scrFloor.cs:1050
                    //   `outlineSprite.enabled = outline`（图标描边层）。实测谱面默认写 false。
                    else if (key == "floorIconOutlines") out.settings.floor_icon_outlines = sc.read_bool() ? 1 : 0;
                    else if (key == "stickToFloors") out.settings.stick_to_floors = sc.read_bool() ? 1 : 0;
                    else if (key == "position") {
                        if (sc.next() == '[') {
                            sc.skip_ws(); out.settings.cam_pos_x = sc.read_number();
                            sc.skip_ws(); out.settings.cam_pos_y = sc.read_number();
                            while (sc.peek() >= 0 && sc.next() != ']');
                        }
                    }
                    else if (key == "rotation") out.settings.cam_rot = sc.read_number();
                    else if (key == "zoom") out.settings.cam_zoom = sc.read_number();
                    else if (key == "pulseOnFloor") out.settings.cam_pulse_on_floor = sc.read_bool();
                    // 原版 trackSettings 里"砖块动画提前量"用的就是 beatsAhead/beatsBehind 这两个键
                    // （EditorConstants.key_trackBeatsAhead = "beatsAhead"），和相机那套同名不同义
                    else if (key == "beatsAhead") { out.settings.beats_ahead = sc.read_number(); out.settings.track_beats_ahead = out.settings.beats_ahead; }
                    else if (key == "beatsBehind") { out.settings.beats_behind = sc.read_number(); out.settings.track_beats_behind = out.settings.beats_behind; }
                    else if (key == "backgroundColor") { sc.read_string(val_str); out.settings.bg_color = parse_hex_color(val_str.data(), val_str.size(), out.settings.bg_color); }
                    else if (key == "trackColor") { sc.read_string(val_str); out.settings.track_color = parse_hex_color(val_str.data(), val_str.size(), out.settings.track_color); }
                    else if (key == "secondaryTrackColor") { sc.read_string(val_str); out.settings.sec_track_color = parse_hex_color(val_str.data(), val_str.size(), out.settings.sec_track_color); }
                    else if (key == "trackStyle") { sc.read_string(val_str); out.settings.track_style = parse_track_style(val_str); }
                    // SRC: scrController.cs:379 `tileSize => baseFloorDimensions.x * 2f`；scrFloor.cs:19/21
                    //   LongDimensions.x=0.75（默认 Long）⇒ tileSize=1.5；ShortDimensions.x=0.5 ⇒ 1.0；
                    //   Custom 用 customFloorDimensions.x*2。粒子的 startSize/shape.radius/velocity 都乘 tileSize。
                    else if (key == "tileShape") {
                        sc.read_string(val_str);
                        if (val_str == "Short") { out.settings.tile_size = 1.0f; out.settings.tile_shape = 0; }
                        else if (val_str == "Custom") { out.settings.tile_size = out.settings.custom_floor_w * 2.0f; out.settings.tile_shape = 2; }
                        else { out.settings.tile_size = 1.5f; out.settings.tile_shape = 1; }
                    }
                    else if (key == "customFloorDimensions") {
                        double cw = 0.75; [[maybe_unused]] double chh = 0.4125;
                        if (sc.peek() == '[') {
                            sc.next(); sc.skip_ws();
                            cw = sc.read_number(); sc.skip_ws();
                            if (sc.peek() == ',') sc.next();
                            sc.skip_ws(); chh = sc.read_number(); sc.skip_ws();
                            if (sc.peek() == ']') sc.next();
                        }
                        out.settings.custom_floor_w = static_cast<float>(cw);
                        if (out.settings.tile_shape == 2) out.settings.tile_size = static_cast<float>(cw) * 2.0f;
                    }
                    else if (key == "trackColorType") { sc.read_string(val_str); out.settings.track_color_type = parse_track_color_type(val_str); }
                    else if (key == "trackColorPulse") { sc.read_string(val_str); out.settings.track_pulse_type = (val_str == "Forward") ? 1 : (val_str == "Backward" ? 2 : 0); }
                    else if (key == "trackPulseLength") out.settings.track_pulse_len = sc.read_number();
                    else if (key == "trackColorAnimDuration") out.settings.track_anim_dur = sc.read_number();
                    else if (key == "trackGlowIntensity") out.settings.track_glow_intensity = sc.read_number();
                    // SRC: LevelData.cs:222 `trackShadowColor => trackSettings.GetNullableColor("trackShadowColor")`
                    //   —— 可空：只有谱面显式写了才覆盖 SetTrackStyle 的风格默认色（scrFloor.cs:1652-1654）。
                    else if (key == "trackShadowColor") {
                        sc.read_string(val_str);
                        // 6.504：`"trackShadowColor": null` 是 ADOFAI 自己序列化出来的"未设置"，
                        //   LevelData.cs:222 走 GetNullableColor ⇒ null 必须当成没有覆盖，
                        //   不能落进 parse_hex_color 的默认值（否则变成不透明黑 a=1.0，
                        //   把 SetTrackStyle 的风格默认色 0.45/0.35 全顶掉）。
                        if (val_str.empty() || val_str == "null") {
                            out.settings.has_track_shadow_color = 0;
                        } else {
                            out.settings.track_shadow_color = parse_hex_color(val_str.data(), val_str.size(), 0xFF000000u);
                            out.settings.has_track_shadow_color = 1;
                        }
                    }
                    else if (key == "trackAnimation") out.settings.track_animation = read_anim_type(sc, val_str);
                    else if (key == "trackDisappearAnimation") out.settings.track_disappear_animation = read_anim_type(sc, val_str);
                    else if (key == "trackBeatsAhead") out.settings.track_beats_ahead = sc.read_number();
                    else if (key == "trackBeatsBehind") out.settings.track_beats_behind = sc.read_number();
                    // 原版全局砖面贴图（LevelData.trackTexture）：空串 = 默认，相对谱面目录
                    else if (key == "trackTexture") {
                        sc.read_string(val_str);
                        if (!val_str.empty()) {
                            auto it = std::find(out.track_textures.begin(), out.track_textures.end(), val_str);
                            if (it == out.track_textures.end()) {
                                out.track_textures.push_back(val_str);
                                out.settings.track_tex_index = static_cast<int32_t>(out.track_textures.size());
                            } else {
                                out.settings.track_tex_index =
                                    static_cast<int32_t>(it - out.track_textures.begin()) + 1;
                            }
                        }
                    }
                    else if (key == "trackTextureScale") {
                        out.settings.track_tex_scale = static_cast<float>(sc.read_number());
                        if (out.settings.track_tex_scale <= 0.0f) out.settings.track_tex_scale = 1.0f;
                    }
                    // 原版默认背景（LevelData.bgShowDefaultBGIfNoImage / bgShowDefaultBGTile /
                    //   bgDefaultBGTileColor / bgDefaultBGShapeType / bgDefaultBGShapeColor / bgImage）
                    else if (key == "bgImage") {
                        sc.read_string(val_str);
                        out.settings.bg_has_image = !val_str.empty();
                        // 6.315：把图名也记下来（原版 scnGame.cs:1905-1912 用它 SetCustomBG）
                        out.settings.bg_image_id = intern_image(out.image_names, img_map, val_str);
                    }
                    else if (key == "bgVideo") sc.read_string(out.settings.bg_video);
                    else if (key == "loopVideo") out.settings.loop_video = sc.read_bool();
                    else if (key == "vidOffset") out.settings.vid_offset_ms = sc.read_number();
                    // SRC: LevelData.cs:277-290 —— 背景图的着色/采样/铺法四项（scnGame.cs:1912 实参）
                    else if (key == "bgImageColor") { sc.read_string(val_str); out.settings.bg_image_color = parse_hex_color(val_str.data(), val_str.size(), out.settings.bg_image_color); }
                    else if (key == "bgDisplayMode") {
                        sc.read_string(val_str);
                        if (val_str == "Unscaled") out.settings.bg_display_mode_set = 1;
                        else if (val_str == "Tiled") out.settings.bg_display_mode_set = 2;
                        else out.settings.bg_display_mode_set = 0;   // FitToScreen
                    }
                    else if (key == "loopBG") out.settings.bg_loop_set = sc.read_bool() ? 1 : 0;
                    else if (key == "lockRot") out.settings.bg_lock_rot_set = sc.read_bool() ? 1 : 0;
                    else if (key == "imageSmoothing") out.settings.bg_image_smoothing = sc.read_bool() ? 1 : 0;
                    else if (key == "scalingRatio") out.settings.bg_scaling_set = static_cast<float>(sc.read_number() / 100.0);
                    else if (key == "parallax") {
                        double px = 100.0, py = 100.0; uint8_t hx = 0, hy = 0;
                        sc.read_nullable_vec2(px, py, hx, hy);
                        if (hx) out.settings.bg_parallax_x = static_cast<float>(px);
                        if (hy) out.settings.bg_parallax_y = static_cast<float>(py);
                    }
                    else if (key == "showDefaultBGIfNoImage") out.settings.bg_show_default_if_no_image = sc.read_bool();
                    else if (key == "showDefaultBGTile") out.settings.bg_default_tile = sc.read_bool();
                    else if (key == "defaultBGTileColor") { sc.read_string(val_str); out.settings.bg_default_tile_color = parse_hex_color(val_str.data(), val_str.size(), out.settings.bg_default_tile_color); }
                    else if (key == "defaultBGShapeType") {
                        sc.read_string(val_str);
                        if (val_str == "SingleColor") out.settings.bg_default_shape_type = 1;
                        else if (val_str == "Disabled") out.settings.bg_default_shape_type = 2;
                        else out.settings.bg_default_shape_type = 0;
                    }
                    else if (key == "defaultBGShapeColor") { sc.read_string(val_str); out.settings.bg_default_shape_color = parse_hex_color(val_str.data(), val_str.size(), out.settings.bg_default_shape_color); }
                    else sc.skip_value();
                }
            }
        } else if (key == "actions") {
            if (sc.next() == '[') {
                while (true) {
                    sc.skip_ws();
                    int ch = sc.peek();
                    if (ch < 0 || ch == ']') { sc.next(); break; }
                    if (ch != '{') { sc.next(); continue; }
                    sc.next(); // '{'

                    int32_t floor = 0;
                    std::string et;
                    uint8_t ev_active = 1;   // SRC: ADOFAI\LevelEvent.cs:35+292 / scnGame.cs:1015 —— active:false 的事件原版直接跳过
                    uint8_t is_mult = 0, has_speed_type = 0, has_mult = 0, has_bpm_val = 0;
                    double bpm_val = 100.0, mult_val = 1.0, dur_val = 0.0, ao_val = 0.0;
                    double dm_val = 100.0;
                    uint8_t pl_val = 2;
                    double px = 0.0, py = 0.0, prot = 0.0, pscale = 100.0, popac = 100.0;
                    uint8_t pjust = 0, pedit = 0;
                    // 6.648：Pause 的 countdownTicks / angleCorrectionDir（scnGame.cs:1149-1159）。
                    //   scrFloor.cs:301 angleCorrectionType 初值 -1（Backward），countdownTicks 初值 0（scrFloor.cs:554）。
                    int32_t pcd_ticks = 0;
                    int8_t pcorr = -1;
                    uint8_t phas_x = 0, phas_y = 0, phas_scale = 0, phas_opac = 0, phas_rot = 0;
                    uint8_t pstick = 0, phas_stick = 0;
                    int32_t mgap_len = 0;
                    uint8_t c_has_col = 0, c_has_style = 0, c_has_outline = 0, c_outline = 0;
                    uint32_t c_col = out.settings.track_color;
                    TrackStyle c_style = out.settings.track_style;
                    uint8_t h_has_icon = 0, h_icon = 0, h_judge = 0;
                    CamRelativeTo cam_rel = CamRelativeTo::Unset;
                    uint8_t cam_min_vfx = 0;
                    EaseType cam_ease = EaseType::Unset;
                    uint8_t has_pos = 0, has_rot = 0, has_zoom = 0;
                    // SRC: ffxCameraPlus.cs:285 `movementTypeUsed = !evnt.disabled["relativeTo"]`，
                    //   以及 positionUsed/rotationUsed/zoomUsed 同款取反。原版"写了但禁用"照样不生效。
                    // 语料里暂时 0 张谱用 disabled 表，纯口径对齐（6.655）。
                    uint8_t cam_dis_rel = 0, cam_dis_pos = 0, cam_dis_rot = 0, cam_dis_zoom = 0;
                    double cam_x = 0.0, cam_y = 0.0, cam_rot = 0.0, cam_zoom = 100.0;
                    int32_t st_off = 0, en_off = 0;
                    uint8_t st_rel = 0, en_rel = 0;
                    uint32_t fl_scol = 0xFFFFFFFF, fl_ecol = 0xFFFFFFFF, ev_col = 0xFFFFFFFF;
                    [[maybe_unused]] uint8_t bg_has_img = 0;
                    // 6.315：CustomBackground 的图像参数（默认值取 LevelEvent 字段缺省）
                    std::string bg_img_name;
                    uint32_t bg_img_col = 0xFFFFFFFF;
                    uint8_t bg_mode = 0, bg_lock = 0, bg_loop = 0, bg_smooth = 1;
                    float bg_scaling = 1.0f;
                    double fl_sop = 100.0, fl_eop = 0.0;
                    uint8_t fl_plane = 1, sh_fade = 1, bl_en = 1, sp_target = 0;
                    // SetFrameRate（ffxSetFrameRatePlus.cs）：enabled + frameRate
                    uint8_t fps_en = 0;
                    double fps_val = 0.0;
                    double sh_str = 100.0, ev_int = 100.0, bl_thresh = 50.0;
                    // 谱面 JSON 里根本没有 "intensity" 字段时，原版 event.intensity = 0（C# 字段默认值），
                    // ffxSetFilterPlus.StartEffect 在 duration==0 时直接 `SetFilter(filter, en, intensity)`，
                    // duration>0 时 tween 到 0。我们的 ev_int 默认 100 会凭空给滤镜一个满强度。
                    bool has_ev_int = false;
                    FilterType f_type = FilterType::None;
                    uint8_t f_dis_others = 0;
                    uint8_t f_tilt_shift_hole = 0;
                    uint8_t f_vintage = 0;
                    uint8_t f_target_type = 0;
                    std::string f_deco_tag;
                    std::string fp_raw;
                    // SetFilterAdvanced 的实际强度都塞在 filterProperties 字符串里
                    double fp_radius = -1.0, fp_intensity = -1.0;
                    double fp_factor = -1.0;
                    double fp_wave_int = -9999.0;
                    double fp_pix = -9999.0;
                    double fp_glitch_adv = -9999.0;
                    // HORB0040：filter_Smooth（TV_WideScreen 的过渡宽度，%）。缺省 -1 = 该字段没出现。
                    double fp_smooth = -1.0;
                    // 6.376：Color_Switching 的 filter_Color（int 模式的原始值）
                    double fp_color = -1e9;
                    double fp_r0 = -1e9, fp_r1 = -1e9, fp_g0 = -1e9, fp_g1 = -1e9;
                    double fp_b0 = -1e9, fp_b1 = -1e9, fp_s0 = -1e9, fp_s1 = -1e9;
                    // 6.379：EXTRA_Rotation 三参（局部副本，缺省同 .ctor）
                    double fp_rot = -1e9, fp_posx = -1e9, fp_posy = -1e9;
                    // 6.376：EdgeEdge 三通道 Amplifier（float % ⇒ /100），未传置 0
                    double fp_amp_r = -1e9, fp_amp_g = -1e9, fp_amp_b = -1e9;
                    // 6.375：SuperComputer _AlphaHexa（float % ⇒ /100），未传置 0
                    double fp_sc_alpha = -1e9;
                    // 6.374：EarthQuake Speed/X/Y（float % ⇒ /100），未传置 0
                    double fp_eq_speed = -1e9, fp_eq_x = -1e9, fp_eq_y = -1e9;
                    // 6.380-6.382 局部副本
                    double fp_diss = -1e9;
                    // 6.431：Colors_Adjust_ColorRGB 四参
                    double fp_car_r = -1e9, fp_car_g = -1e9, fp_car_b = -1e9, fp_car_br = -1e9;
                    double fp_rr = -1e9, fp_rg = -1e9, fp_rb = -1e9;
                    double fp_gr = -1e9, fp_gg = -1e9, fp_gb = -1e9;
                    double fp_br = -1e9, fp_bg = -1e9, fp_bb = -1e9;
                    double fp_cr = -1e9, fp_cg = -1e9, fp_cb = -1e9;
                    double fp_sw = -1e9, fp_fd = -1e9;
                    uint32_t fp_rgbcol = 0xFFFFFFu;   // 6.433：Color_RGB 的 filter_ColorRGB
                    double fp_dc_col = -1e9;          // 6.435：Colors_DarkColor 的 filter_Colors
                    double fp_yuv_y = -1e9, fp_yuv_u = -1e9, fp_yuv_v = -1e9;   // 6.436
                    double fp_hsv_h = -1e9, fp_hsv_s = -1e9, fp_hsv_v = -1e9;   // 6.437
                    double fp_heat_dis = -1e9, fp_bf_size = -1e9, fp_bf_dis = -1e9, fp_cp_gamma = -1e9;   // 6.438-6.440
                    double fp_lens_cx = -1e9, fp_lens_cy = -1e9, fp_lens_dis = -1e9, fp_spot_r = -1e9;   // 6.441-6.442
    double fp_flush_value = -1e9;   // 6.444
    double fp_dotc_n = -1e9;   // 6.446
    double fp_fly_dist = -1e9, fp_fly_fade = -1e9, fp_fly_zoom = -1e9;   // 6.447
    double fp_zebra_value = -1e9;   // 6.449：FX_ZebraColor 的 filter_Value
    double fp_vig_size = -1e9;   // 6.450/6.451：Circle/HV 的 filter_Size（%）
    double fp_tun_val = -1e9, fp_tun_val2 = -1e9, fp_tun_int = -1e9;   // 6.452：Vision_Tunnel 三参
                    // 6.533：显式标志（取代 cp_zoomfade = −100 的合成哨兵，见 chart.h FilterEvent 注释）
                    uint8_t cp_hole = 0;
                    uint8_t cp_vintage = 0;
                    int32_t fp_fast = 1;
                    uint8_t f_movie = 0;
                    // TV_Chromatical2 的四个字段（原始百分比，-1 = 该字段没出现）
                    double cp_aber = -1.0, cp_fade = -1.0, cp_zoomfade = -1.0, cp_zoomspeed = -1.0;
                    // Noise_TV_3 的三个字段（原始百分比，-1 = 没出现）
                    double tv_fade = -9999.0, tv_add = -9999.0, tv_dist = -9999.0;
                    // CameraFilterPack_Color_Noise 的 Noise 字段（原始百分比，-9999 = 没出现）
                    double cp_noise = -9999.0;
                    // CameraFilterPack_Colors_Brightness 的 filter__Brightness（原始百分比，-1e9 = 没出现）
                    double cp_bright = -1e9;
                    // CameraFilterPack_Colors_BleachBypass 的 filter_Value（原始百分比，-1e9 = 没出现）
                    double cp_bleach = -1e9;
                    // 6.415：Edge_Sigmoid 的 filter_Gain（原始百分比，-1e9 = 没出现）
                    double cp_edge_gain = -1e9;
                    double cp_tvrgb_dist = -1e9;
                    double cp_gb_bright = -1e9;   // 6.420：FX_8bits_gb 的 filter_Brightness
                    double cp_toon_thr = -1e9;
                    double cp_toon_dot = -1e9;
                    double cp_comics_dot = -1e9;
                    double cp_lines_s = -1e9;
                    double cp_lines_p = -1e9;
    double cp_fxgrid_s = -1e9;
    double cp_scan_size = -1e9;
    double cp_scan_speed = -1e9;
    double cp_cthr = -1e9;
    double cp_np_gamma = -1e9;
    double cp_np_colors = -1e9;
    double cp_np_green = -1e9;
                    // 6.405：TV_Artefact 的 Colorisation / Parasite / Noise（原始百分比，-9999 = 没出现）
                    double av_c = -9999.0, av_p = -9999.0, av_n = -9999.0;
                    // CameraFilterPack_Glow_Glow_Color / Glow_Glow（原始值，-9999 = 没出现）
                    double gp_amount = -9999.0, gp_thr = -9999.0, gp_prec = -9999.0, gp_int = -9999.0;
                    uint32_t gp_rgb = 0xFFFFFFu;
                    uint8_t f_tvnoise = 0;
                    // 6.535：Center 的「没出现」改用 -1 哨兵（原 0.5 直接当缺省，丢掉了"这次事件有没有这个键"
                    //   的信息，无法实现 advanced 首启写 0 / 已启动保持当前 的原版语义）。缺省值由 vfx.cpp 的 ap() 决定。
                    double cp_movx = -1.0, cp_movy = -1.0;
                    double st_x = 1.0, st_y = 1.0;
                    std::string ev_tag, deco_tag, deco_img, ev_target_mode;
                    // 6.416：SetParticle 是否带粒子参数。ffxSetParticlePlus.cs:276-304 把
                    //   maxParticles / emissionRate / particleSize 从**事件**写进粒子系统，谱面省略这些键
                    //   ⇒ GetInt/GetFloat 取默认 0 ⇒ emissionRate=0、maxParticles=0，发射器等于静默
                    //   （useXxx = !evnt.disabled["x"]，键缺失不算 disabled）。SUPERMIX 的 32 条 SetParticle
                    //   全部只有 floor/tag/targetMode/duration/ease，所以原版这些粒子从头到尾不发射。
                    [[maybe_unused]] uint8_t sp_has_params = 0;
                    double d_sx = 100.0, d_sy = 100.0;
                    uint8_t d_has_sx = 0, d_has_sy = 0, d_vis = 1;
                    double par_x = 0.0, par_y = 0.0, par_ox = 0.0, par_oy = 0.0;
                    int32_t d_depth = 0;
                    uint32_t md_mask = 0;
    double mpiv_x = 0.0, mpiv_y = 0.0;
    double mcrop_x = 0.0, mcrop_y = 0.0;
    double morig_w = 0.0, morig_h = 0.0;
    uint8_t mrel = 3;
                    uint8_t md_mask_type = 0, md_use_mdepth = 0;
                    int32_t md_mfront = 0, md_mback = 0;
                    std::string md_mask_target;
                    uint8_t md_smoothing = 1;
                    uint8_t rep_is_floor = 0, rep_exec = 1;
                    int32_t rep_cnt = 0, rep_fcount = 0;
                    double rep_interval = 1.0;
                    // AnimateTrack（原版 ffxChangeTrack + ffxFloorAppear/DisappearPlus）
                    uint8_t an_has_ap = 0, an_ap = 0, an_has_dp = 0, an_dp = 0;
                    double an_ba = 3.0, an_bb = 4.0;
                    uint8_t dis_ap = 0, dis_dp = 0;
                    // ChangeTrack（原版 scnGame L608：整段换轨道颜色状态）
                    uint8_t cs_has_c2 = 0, cs_has_type = 0, cs_has_pulse = 0, cs_has_dur = 0, cs_has_plen = 0;
                    uint32_t cs_c2 = 0xFFFFFFFF;
                    uint8_t cs_type = 0, cs_pulse = 0;
                    double cs_dur = 0.0, cs_plen = 0.0;
                    uint8_t cs_has_tex = 0, cs_has_txs = 0, dis_tex = 0, dis_txs = 0;
                    std::string cs_tex;
                    double cs_txs = 1.0;
                    double cs_glow = 100.0; uint8_t cs_has_glow = 0;
                    // 2.9 新事件（HORB0023）
                    double sc_x = 0.0, sc_y = 0.0;
                    uint8_t sc_has_x = 0, sc_has_y = 0;
                    // HORB0077：SetPlanetRotation 的缓动三元组（原版 LevelEditorProperties 字段名）
                    int32_t pr_parts = 1; uint8_t pr_behavior = 0;   // behavior: 0 = Mirror, 1 = Repeat
                    std::string cond_p, cond_e, cond_l, cond_ve, cond_vl, cond_te, cond_tl, cond_miss, cond_loss, cond_oncp, cond_hit, cond_barely;
                    std::string in_tag; uint8_t in_target = 0, in_state = 0; bool in_ignore = false;
                    std::string snd_hitsound, hold_start, hold_loop, hold_end, hold_mid;
                    std::string hold_mid_type, hold_mid_rel;
                    // 缺键默认值：**不是 0**。`LevelEvent.Decode` 在读完 JSON 后会把每个缺失的属性补成
                    //   `LevelEventInfo.value_default` 并存进 data（`ADOFAI/LevelEvent.cs:299-321`），
                    //   所以 `ffxSetHitsound.cs:23`、`ffxPlaySound.cs:100-103`、`ffxSetHoldsound.cs:31-32`
                    //   里的 `GetInt/GetFloat` 永远拿得到值（`LevelEventInfo` 的 schema 不在反编译子集里）。
                    //   这里沿用编辑器新建事件的缺省（`scnEditor.cs:6528` hitsoundVolume=100；pitch/delay 同 UI 缺省）。
                    double snd_vol = 100.0, snd_pitch = 100.0, snd_off = 0.0, snd_dur = 0.0, hold_vol = 100.0;
                    // SetHitsound 的 gameSound（GameSound 枚举：0 = Hitsound, 1 = Midspin）
                    uint8_t snd_game_sound = 0;
                    double hold_mid_delay = 0.5;
                    uint8_t hold_landing_anim = 0;
                    double dim_len = 100.0, dim_wid = 100.0;
                    int32_t tap_cnt = 0, chk_off = 0;
                    uint8_t fi_icon = FI_NONE, fi_flip = 0, fi_gray = 0;
                    double fi_angle = 0.0;
                    std::string hud_title, dec_text_val; uint32_t hud_col = 0xFFFFFFFF;
                    uint8_t hud_has_title = 0, hud_has_col = 0;
                    // SetDefaultText：defaultTextShadowColor / levelTitlePosition
                    uint32_t hud_shadow = 0x00000000u; uint8_t hud_has_shadow = 0;
                    double hud_px = 0.0, hud_py = 0.0; uint8_t hud_has_pos = 0;
                    std::string hud_congrats, hud_perfect;
                    // SRC: ffxSetObjectPlus.cs:238-283 —— SetObject 的 18 个字段（has_* = 键存在即生效）
                    uint32_t so_pcol = 0x00000000u, so_pcol2 = 0x00000000u;
                    uint8_t so_has_pcol = 0, so_has_pcol2 = 0;
                    double so_angle = 0.0; uint8_t so_has_angle = 0;
                    [[maybe_unused]] uint8_t so_coltype = 0, so_has_coltype = 0;
                    uint32_t so_col = 0x00000000u, so_col2 = 0x00000000u;
                    uint8_t so_has_col = 0, so_has_col2 = 0;
                    // 注意：SetObject 的 trackColorType / trackStyle 是**对象侧枚举**
                    //   （ffxSetObjectPlus.cs:26 `public FloorDecorationColorType trackColorType`、
                    //    :46 `public TrackStyle trackStyle`），先存原文再按 AddObject 的同一套编号换算
                    std::string so_coltype_str, so_style_str;
                    uint8_t so_has_coltype_str = 0, so_has_style_str = 0;
                    double so_anim = 1.0; uint8_t so_has_anim = 0;
                    double so_opac = 1.0; uint8_t so_has_opac = 0;
                    uint8_t so_icon = 0, so_has_icon = 0;
                    double so_icon_angle = 0.0; uint8_t so_has_icon_angle = 0;
                    uint8_t so_icon_flip = 0, so_has_icon_flip = 0;
                    uint8_t so_red_swirl = 0, so_has_red_swirl = 0;
                    uint8_t so_gray_ss = 0, so_has_gray_ss = 0;
                    uint8_t so_glow_en = 0, so_has_glow_en = 0;
                    uint32_t so_glow_col = 0x00000000u; uint8_t so_has_glow_col = 0;
                    uint8_t so_outline = 0, so_has_outline = 0;
                    uint8_t so_sync_depth = 0, so_has_sync_depth = 0;
                    double dim_has_len = 0.0, dim_has_wid = 0.0;
                    // HORB0078：SetParticle 参数（原版 ffxSetParticlePlus.Decode）与 EmitParticle.count
                    uint8_t spc_col = 0, spc_life = 0, spc_size = 0, spc_sol = 0, spc_vel = 0;
                    uint8_t spc_rad = 0, spc_rate = 0, spc_max = 0, spc_sim = 0, spc_arc = 0;
                    uint8_t spc_shape = 0, spc_lrot = 0, spc_lscale = 0, spc_rotot = 0;
                    [[maybe_unused]] uint32_t spc_color = 0xFFFFFFFFu;
                    double spc_life_v = 1.0, spc_size_v = 10.0, spc_sol0 = 100.0, spc_sol1 = 100.0;
                    double spc_size_lo = 10.0, spc_size_hi = 10.0;
                    double spc_vx0 = 0.0, spc_vx1 = 0.0, spc_vy0 = 0.0, spc_vy1 = 0.0;
                    double spc_rad_v = 1.0, spc_rate_v = 10.0, spc_max_v = 1000.0, spc_sim_v = 100.0, spc_arc_v = 360.0;
                    int32_t spc_shape_v = 0, spc_lrot_v = 0, spc_lscale_v = 0;
                    double spc_rotot_v = 0.0, spc_rotot_lo = 0.0, spc_rotot_hi = 0.0;
                    int32_t emit_count_v = 0;
                    // FloatPair（[min,max]）读取：原版 PropertyType.FloatPair。缺省/异常保持原值。
                    auto read_fpair = [&](double& a, double& b) -> bool {
                        sc.skip_ws_only();
                        if (sc.peek() != '[') { sc.skip_value(); return false; }
                        sc.next(); sc.skip_ws();
                        bool got = false;
                        if (sc.peek() >= 0 && sc.peek() != ']') { a = sc.read_number(); got = true; }
                        sc.skip_ws();
                        while (sc.peek() >= 0 && sc.peek() != ']' && sc.peek() != ',') sc.next();
                        if (sc.peek() == ',') { sc.next(); sc.skip_ws(); if (sc.peek() >= 0 && sc.peek() != ']') { b = sc.read_number(); got = true; } }
                        int g = 0;
                        while (sc.peek() >= 0 && g < 4096) { if (sc.next() == ']') break; ++g; }
                        if (!got) b = a;
                        return got;
                    };
                    // velocity：Vector2Range = [[x0,y0],[x1,y1]]（SRC: scrParticleDecoration.cs:176-178）
                    auto read_vrange = [&]() -> bool {
                        sc.skip_ws_only();
                        if (sc.peek() != '[') { sc.skip_value(); return false; }
                        sc.next(); sc.skip_ws();
                        double a0 = 0, a1 = 0, b0 = 0, b1 = 0;
                        bool got = read_fpair(a0, a1);      // Item1 = (x, y)
                        sc.skip_ws();
                        while (sc.peek() >= 0 && sc.peek() != '[' && sc.peek() != ']') sc.next();
                        bool got2 = false;
                        if (sc.peek() == '[') got2 = read_fpair(b0, b1);
                        int g = 0;
                        while (sc.peek() >= 0 && g < 4096) { if (sc.next() == ']') break; ++g; }
                        if (!got || !got2) return false;
                        spc_vx0 = std::min(a0, b0); spc_vx1 = std::max(a0, b0);
                        spc_vy0 = std::min(a1, b1); spc_vy1 = std::max(a1, b1);
                        return true;
                    };
                    // MinMaxGradient：取 color1 与 gradient1 里 colorKeys/alphaKeys 的平均值
                    // （SRC: ffxSetParticlePlus.cs:274 `evnt.GetMinMaxGradient("color")`）
                    float spc_alpha = 1.0f;
                    auto read_gradient = [&](uint32_t& col_out, float& alpha_out) -> bool {
                        sc.skip_ws_only();
                        if (sc.peek() != '{') { sc.skip_value(); return false; }
                        sc.next();
                        std::vector<GradAlphaKey> akeys;
                        std::vector<GradColorKey> ckeys;
                        std::function<void()> read_key_arrays;
                        read_key_arrays = [&]() {
                            // 已在 '[' 之前
                            if (sc.peek() != '[') { sc.skip_value(); return; }
                            sc.next();
                            while (true) {
                                sc.skip_ws();
                                int c2 = sc.peek();
                                if (c2 < 0) break;
                                if (c2 == ']') { sc.next(); break; }
                                if (c2 == ',') { sc.next(); continue; }
                                if (c2 != '{') { sc.skip_value(); continue; }
                                sc.next();
                                double kt = 0.0;
                                double av = -1.0; std::string cv;
                                while (true) {
                                    sc.skip_ws();
                                    int c3 = sc.peek();
                                    if (c3 < 0) break;
                                    if (c3 == '}') { sc.next(); break; }
                                    if (c3 == ',') { sc.next(); continue; }
                                    std::string k3;
                                    if (!sc.read_string(k3)) break;
                                    sc.skip_ws();
                                    if (sc.peek() == ':') sc.next();
                                    sc.skip_ws();
                                    if (k3 == "time") kt = sc.read_number();
                                    else if (k3 == "alpha") av = sc.read_number();
                                    else if (k3 == "color") { if (sc.peek() == '"') sc.read_string(cv); else sc.skip_value(); }
                                    else sc.skip_value();
                                }
                                if (av >= 0.0) akeys.push_back({kt, av});
                                if (!cv.empty()) {
                                    uint32_t c8 = parse_hex_color(cv.data(), cv.size(), 0xFFFFFFFFu);
                                    ckeys.push_back({kt, static_cast<double>(c8 & 0xFF), static_cast<double>((c8 >> 8) & 0xFF), static_cast<double>((c8 >> 16) & 0xFF)});
                                }
                            }
                        };
                        while (true) {
                            sc.skip_ws();
                            int ch = sc.peek();
                            if (ch < 0) break;
                            if (ch == '}') { sc.next(); break; }
                            if (ch == ',') { sc.next(); continue; }
                            std::string k2;
                            if (!sc.read_string(k2)) break;
                            sc.skip_ws();
                            if (sc.peek() == ':') sc.next();
                            sc.skip_ws();
                            if (k2 == "color1" && sc.peek() == '"') { std::string v; sc.read_string(v); col_out = parse_hex_color(v.data(), v.size(), col_out); }
                            else if (k2 == "gradient1" && sc.peek() == '{') {
                                sc.next();
                                while (true) {
                                    sc.skip_ws();
                                    int c3 = sc.peek();
                                    if (c3 < 0) break;
                                    if (c3 == '}') { sc.next(); break; }
                                    if (c3 == ',') { sc.next(); continue; }
                                    std::string k3;
                                    if (!sc.read_string(k3)) break;
                                    sc.skip_ws();
                                    if (sc.peek() == ':') sc.next();
                                    sc.skip_ws();
                                    if (k3 == "alphaKeys" || k3 == "colorKeys") read_key_arrays();
                                    else sc.skip_value();
                                }
                            }
                            else if ((k2 == "alphaKeys" || k2 == "colorKeys") && sc.peek() == '[') read_key_arrays();
                            else sc.skip_value();
                        }
                        integrate_color_keys(ckeys, col_out);
                        if (!akeys.empty()) alpha_out = static_cast<float>(integrate_alpha_keys(akeys));
                        return true;
                    };

                    ho::events::ParseTemps T{
                        out, img_map, twirl_floors, setspeeds, multiplanets, pauses, freeroams,
                        holds, postracks, colortracks, hides, raw_cams, raw_flashes,
                        raw_shakes, raw_bgs, raw_setparticles, raw_emitparticles, raw_blooms, raw_fps,
                        raw_scale_planets, raw_scale_radii, raw_moves, raw_recolors, raw_filters, raw_screen_tiles,
                        raw_halls, raw_move_decos, raw_repeats, raw_anims, raw_colors, raw_scrolls,
                        raw_planet_eases, raw_scale_margins, raw_conds, raw_inputs, raw_sounds, raw_holdsounds,
                        raw_dims, raw_taps, raw_icons, raw_hudtexts, raw_set_texts, raw_set_objects,
                        raw_checks, floor, et, ev_active, is_mult, has_speed_type,
                        has_mult, has_bpm_val, bpm_val, mult_val, dur_val, ao_val,
                        dm_val, pl_val, px, py, prot, pscale,
                        popac, pjust, pedit, pcd_ticks, pcorr, phas_x, phas_y, phas_scale,
                        phas_opac, phas_rot, pstick, phas_stick, mgap_len, c_has_col,
                        c_has_style, c_has_outline, c_outline, c_col, c_style, h_has_icon,
                        h_icon, h_judge, cam_rel, cam_min_vfx, cam_ease, has_pos, has_rot,
                        has_zoom, cam_x, cam_y, cam_rot, cam_zoom, st_off,
                        en_off, st_rel, en_rel, fl_scol, fl_ecol, ev_col,
                        bg_img_name, bg_img_col, bg_mode, bg_lock, bg_loop, bg_scaling, bg_smooth,
                        fl_sop, fl_eop, fl_plane, sh_fade, bl_en, sp_target,
                        fps_en, fps_val, sh_str, ev_int, bl_thresh, has_ev_int,
                        f_type, f_dis_others, f_tilt_shift_hole, f_vintage, f_target_type, f_deco_tag,
                        fp_raw, fp_radius, fp_intensity, fp_factor, fp_wave_int, fp_pix,
                        fp_glitch_adv, fp_smooth, fp_color, fp_r0, fp_r1, fp_g0,
                        fp_g1, fp_b0, fp_b1, fp_s0, fp_s1, fp_rot,
                        fp_posx, fp_posy, fp_amp_r, fp_amp_g, fp_amp_b, fp_sc_alpha,
                        fp_eq_speed, fp_eq_x, fp_eq_y, fp_diss, fp_car_r, fp_car_g,
                        fp_car_b, fp_car_br, fp_rr, fp_rg, fp_rb, fp_gr,
                        fp_gg, fp_gb, fp_br, fp_bg, fp_bb, fp_cr,
                        fp_cg, fp_cb, fp_sw, fp_fd, fp_rgbcol, fp_dc_col,
                        fp_yuv_y, fp_yuv_u, fp_yuv_v, fp_hsv_h, fp_hsv_s, fp_hsv_v,
                        fp_heat_dis, fp_bf_size, fp_bf_dis, fp_cp_gamma, fp_lens_cx, fp_lens_cy,
                        fp_lens_dis, fp_spot_r, fp_flush_value, fp_dotc_n, fp_fly_dist, fp_fly_fade, fp_fly_zoom,
                        fp_zebra_value, fp_vig_size, fp_tun_val, fp_tun_val2, fp_tun_int, cp_hole,
                        cp_vintage, fp_fast, f_movie, cp_aber, cp_fade, cp_zoomfade,
                        cp_zoomspeed, tv_fade, tv_add, tv_dist, cp_noise, cp_bright,
                        cp_bleach, cp_edge_gain, cp_tvrgb_dist, cp_gb_bright, cp_toon_thr, cp_toon_dot,
                        cp_comics_dot, cp_lines_s, cp_lines_p, cp_fxgrid_s, cp_scan_size, cp_scan_speed,
                        cp_cthr, cp_np_gamma, cp_np_colors, cp_np_green, av_c, av_p,
                        av_n, gp_amount, gp_thr, gp_prec, gp_int, gp_rgb,
                        f_tvnoise, cp_movx, cp_movy, st_x, st_y, ev_tag,
                        deco_tag, deco_img, ev_target_mode, d_sx, d_sy, d_has_sx,
                        d_has_sy, d_vis, par_x, par_y, par_ox, par_oy,
                        d_depth, md_mask, mpiv_x, mpiv_y, mcrop_x, mcrop_y, morig_w, morig_h, mrel, md_mask_type,
                        md_use_mdepth, md_mfront, md_mback, md_mask_target, md_smoothing, rep_is_floor, rep_exec,
                        rep_cnt, rep_fcount, rep_interval, an_has_ap, an_ap, an_has_dp,
                        an_dp, an_ba, an_bb, dis_ap, dis_dp, cs_has_c2,
                        cs_has_type, cs_has_pulse, cs_has_dur, cs_has_plen, cs_c2, cs_type,
                        cs_pulse, cs_dur, cs_plen, cs_has_tex, cs_has_txs, dis_tex,
                        dis_txs, cs_tex, cs_txs, cs_glow, cs_has_glow, sc_x,
                        sc_y, sc_has_x, sc_has_y, pr_parts, pr_behavior, cond_p,
                        cond_e, cond_l, cond_ve, cond_vl, cond_te, cond_tl,
                        cond_miss, cond_loss, cond_oncp, cond_hit, cond_barely, in_tag,
                        in_target, in_state, in_ignore, snd_hitsound, hold_start, hold_loop, hold_end,
                        hold_mid, hold_mid_type, hold_mid_rel, snd_vol, snd_pitch, snd_off,
                        snd_dur, hold_vol, hold_mid_delay, hold_landing_anim, dim_len, dim_wid,
                        tap_cnt, chk_off, fi_icon, fi_flip, fi_gray, fi_angle,
                        hud_title, dec_text_val, hud_col, hud_has_title, hud_has_col, hud_shadow,
                        hud_has_shadow, hud_px, hud_py, hud_has_pos, hud_congrats, hud_perfect,
                        so_pcol, so_pcol2, so_has_pcol, so_has_pcol2, so_angle, so_has_angle,
                        so_col, so_col2, so_has_col, so_has_col2, so_coltype_str, so_style_str,
                        so_has_coltype_str, so_has_style_str, so_anim, so_has_anim, so_opac, so_has_opac,
                        so_icon, so_has_icon, so_icon_angle, so_has_icon_angle, so_icon_flip, so_has_icon_flip,
                        so_red_swirl, so_has_red_swirl, so_gray_ss, so_has_gray_ss, so_glow_en, so_has_glow_en,
                        so_glow_col, so_has_glow_col, so_outline, so_has_outline, so_sync_depth, so_has_sync_depth,
                        dim_has_len, dim_has_wid, spc_col, spc_life, spc_size, spc_sol,
                        spc_vel, spc_rad, spc_rate, spc_max, spc_sim, spc_arc,
                        spc_shape, spc_lrot, spc_lscale, spc_rotot, spc_life_v, spc_size_v,
                        spc_sol0, spc_sol1, spc_size_lo, spc_size_hi, spc_vx0, spc_vx1,
                        spc_vy0, spc_vy1, spc_rad_v, spc_rate_v, spc_max_v, spc_sim_v,
                        spc_arc_v, spc_shape_v, spc_lrot_v, spc_lscale_v, spc_rotot_v, spc_rotot_lo,
                        spc_rotot_hi, emit_count_v, spc_alpha, snd_game_sound
                    };
                    while (true) {
                        sc.skip_ws();
                        int kch = sc.peek();
                        if (kch < 0 || kch == '}') { sc.next(); break; }
                        if (kch != '"') { sc.next(); continue; }
                        sc.read_string(key);
                        sc.skip_ws_only();
                        if (sc.peek() == ':') sc.next();
                        sc.skip_ws_only();

                        if (key == "floor") floor = static_cast<int32_t>(sc.read_int());
                        else if (key == "eventType") { sc.read_string(et); et = ho::parse::canon_event_type(et); }
                        else if (key == "eventTag") sc.read_string(ev_tag);
                        else if (key == "active") ev_active = sc.read_bool() ? 1 : 0;
                        else if (key == "tag") sc.read_string(deco_tag);
                        else if (key == "targetMode") sc.read_string(ev_target_mode);
                        // ---- HORB0078：SetParticle 的参数（原版 ffxSetParticlePlus.Decode:271-319）----
                        //   注意 disabled 语义：谱面没写这个键 ⇒ 原版 useXxx=false ⇒ 参数不动。
                        //   所以这里只记「出现过」的键，事件分支按 has_* 决定要不要生成补间。
                        else if (key == "count") { emit_count_v = static_cast<int32_t>(sc.read_int()); }
                        else if (key == "emissionRate") {
                            double a = 10.0, b = 10.0;
                            if (read_fpair(a, b)) { spc_rate = 1; spc_rate_v = 0.5 * (a + b); }
                        }
                        else if (key == "maxParticles") { spc_max = 1; spc_max_v = static_cast<double>(sc.read_int()); }
                        else if (key == "particleSize") {
                            double a = 10.0, b = 10.0;
                            if (read_fpair(a, b)) { spc_size = 1; spc_size_v = 0.5 * (a + b); spc_size_lo = a; spc_size_hi = b; }
                        }
                        else if (key == "particleLifetime") {
                            double a = 1.0, b = 1.0;
                            if (read_fpair(a, b)) { spc_life = 1; spc_life_v = 0.5 * (a + b); }
                        }
                        else if (key == "sizeOverLifetime") {
                            double a = 100.0, b = 100.0;
                            if (read_fpair(a, b)) { spc_sol = 1; spc_sol0 = a; spc_sol1 = b; }
                        }
                        else if (key == "velocity") { if (read_vrange()) spc_vel = 1; }
                        else if (key == "shapeRadius") { spc_rad = 1; spc_rad_v = sc.read_number(); }
                        else if (key == "simulationSpeed") { spc_sim = 1; spc_sim_v = sc.read_number(); }
                        else if (key == "arc") { spc_arc = 1; spc_arc_v = sc.read_number(); }
                        else if (key == "shapeType") {
                            if (sc.peek() == '"') { sc.read_string(val_str); spc_shape = 1; spc_shape_v = (val_str == "Rectangle") ? 1 : 0; }
                            else sc.skip_value();
                        }
                        else if (key == "rotationOverTime") {
                            double a = 0.0, b = 0.0;
                            if (read_fpair(a, b)) { spc_rotot = 1; spc_rotot_v = 0.5 * (a + b); spc_rotot_lo = a; spc_rotot_hi = b; }
                        }
                        else if (key == "lockRotation") { spc_lrot = 1; spc_lrot_v = sc.read_bool() ? 1 : 0; }
                        else if (key == "lockScale") { spc_lscale = 1; spc_lscale_v = sc.read_bool() ? 1 : 0; }
                        else if (key == "visible") { d_vis = sc.read_bool() ? 1 : 0; md_mask |= (1u << 0); }
                        // 6.513：pivotOffset（SUPERMIX 34 处）——scrVisualDecoration 的旋转/缩放支点，
                        //   ffxMoveDecorationsPlus.cs:235-271 按绝对量补间后写回 dec.pivotOffset。
                        else if (key == "pivotOffset" && et == "MoveDecorations") {
                            double vx = 0.0, vy = 0.0; uint8_t hx = 0, hy = 0;
                            sc.read_nullable_vec2(vx, vy, hx, hy);
                            mpiv_x = vx; mpiv_y = vy;
                            if (hx) md_mask |= (1u << 18);
                            if (hy) md_mask |= (1u << 19);
                        }
                        else if (key == "cropPivotOffset" && et == "MoveDecorations") {
                            double vx = 0.0, vy = 0.0; uint8_t hx = 0, hy = 0;
                            sc.read_nullable_vec2(vx, vy, hx, hy);
                            if (hx) { mcrop_x = vx; md_mask |= (1u << 22); }
                            if (hy) { mcrop_y = vy; md_mask |= (1u << 23); }
                        }
                        else if (key == "originalSize" && (et == "MoveDecorations" || et == "CustomBackground")) {
                            double vx = 0.0, vy = 0.0; uint8_t hx = 0, hy = 0;
                            sc.read_nullable_vec2(vx, vy, hx, hy);
                            if (hx || hy) {
                                morig_w = vx;
                                morig_h = vy;
                                if (et == "MoveDecorations") md_mask |= (1u << 24);
                            }
                        }
                        // 6.516：relativeTo（SUPERMIX 20 处：LastPosition 12 / Camera 3 / RedPlanet 2 / BluePlanet 2 / CameraAspect 1）
                        //   SRC ffxMoveDecorationsPlus.cs:436-441 `movementType = (DecPlacementType)evnt["relativeTo"]`；
                        //   :139-141 非 LastPosition 时 `dec.SetPlacementType(movementType)`（换参照系并重算 startPos）。
                        else if (key == "relativeTo" && et == "MoveDecorations") {
                            sc.read_string(val_str);
                            mrel = (val_str == "Tile") ? 0 : (val_str == "Camera") ? 1
                                 : (val_str == "Global") ? 2 : (val_str == "RedPlanet") ? 3
                                 : (val_str == "BluePlanet") ? 4 : (val_str == "LastPosition") ? 6 : 5;
                            md_mask |= (1u << 20);
                        }
                        else if (key == "decorationImage") { sc.read_string(deco_img); if (!deco_img.empty()) md_mask |= (1u << 13); }
                        else if (key == "depth") { d_depth = static_cast<int32_t>(sc.read_int()); md_mask |= (1u << 8); }
                        else if (key == "maskingType") {
                            if (sc.peek() == '"') {
                                sc.read_string(val_str);
                                if (val_str == "Mask") md_mask_type = 1;
                                else if (val_str == "VisibleInsideMask") md_mask_type = 2;
                                else if (val_str == "VisibleOutsideMask") md_mask_type = 3;
                                else md_mask_type = 0;
                                md_mask |= (1u << 14);
                            } else sc.skip_value();
                        }
                        else if (key == "useMaskingDepth") { md_use_mdepth = sc.read_bool() ? 1 : 0; md_mask |= (1u << 15); }
                        else if (key == "maskingFrontDepth") { md_mfront = static_cast<int32_t>(sc.read_int()); md_mask |= (1u << 16); }
                        else if (key == "maskingBackDepth") { md_mback = static_cast<int32_t>(sc.read_int()); md_mask |= (1u << 17); }
                        else if (key == "maskingTarget") { sc.read_string(md_mask_target); md_mask |= (1u << 21); }
                        else if (key == "imageSmoothing") {
                            const uint8_t sm = sc.read_bool() ? 1 : 0;
                            bg_smooth = sm;
                            if (et == "MoveDecorations") { md_smoothing = sm; md_mask |= (1u << 25); }
                        }
                        else if (key == "repeatType") { sc.read_string(val_str); rep_is_floor = (val_str == "Floor") ? 1 : 0; }
                        else if (key == "repetitions") rep_cnt = static_cast<int32_t>(sc.read_int());
                        else if (key == "floorCount") rep_fcount = static_cast<int32_t>(sc.read_int());
                        else if (key == "interval") rep_interval = sc.read_number();
                        else if (key == "executeOnCurrentFloor") rep_exec = sc.read_bool() ? 1 : 0;
                        else if (key == "parallax") {
                            uint8_t hx = 0, hy = 0;
                            sc.read_nullable_vec2(par_x, par_y, hx, hy);
                            if (hx) md_mask |= (1u << 9);
                            if (hy) md_mask |= (1u << 10);
                        }
                        else if (key == "parallaxOffset") {
                            uint8_t hx = 0, hy = 0;
                            sc.read_nullable_vec2(par_ox, par_oy, hx, hy);
                            if (hx) md_mask |= (1u << 11);
                            if (hy) md_mask |= (1u << 12);
                        }
                        else if (key == "speedType") { sc.read_string(val_str); is_mult = (val_str == "Multiplier") ? 1 : 0; has_speed_type = 1; }
                        else if (key == "beatsPerMinute") {
                            if (sc.peek() == 'n') sc.skip_value();
                            else { bpm_val = sc.read_number(); has_bpm_val = 1; }
                        }
                        else if (key == "bpmMultiplier") {
                            if (sc.peek() == 'n') sc.skip_value();
                            else { mult_val = sc.read_number(); has_mult = 1; }
                        }
                        else if (key == "planets") { sc.read_string(val_str); pl_val = (val_str == "ThreePlanets") ? 3 : 2; }
                        else if (key == "duration") dur_val = sc.read_number();
                        // 6.648：Pause 的另两个字段（scnGame.cs:1149-1159）。angleCorrectionDir 原版是
                        //   TryGet<float>，但谱面里"Backward/Forward/None"与 -1/0/1 两种写法都有，都收。
                        else if (key == "countdownTicks") pcd_ticks = static_cast<int32_t>(sc.read_number());
                        else if (key == "angleCorrectionDir") {
                            if (sc.peek() == '"') {
                                sc.read_string(val_str);
                                pcorr = (val_str == "Forward") ? 1 : (val_str == "Backward" ? -1 : 0);
                            } else {
                                pcorr = static_cast<int8_t>(sc.read_number());
                            }
                        }
                        else if (key == "distanceMultiplier") dm_val = sc.read_number();
                        else if (key == "angleOffset") ao_val = sc.read_number();
                        else if (key == "positionOffset" || key == "position") {
                            sc.read_nullable_vec2(px, py, phas_x, phas_y);
                            cam_x = px; cam_y = py;
                            has_pos = (phas_x ? 1 : 0) | (phas_y ? 2 : 0);
                            if (phas_x) md_mask |= (1u << 1);
                            if (phas_y) md_mask |= (1u << 2);
                        }
                        else if (key == "rotation" || key == "rotationOffset") {
                            if (sc.peek() == 'n') sc.skip_value();
                            else { prot = cam_rot = sc.read_number(); has_rot = 1; phas_rot = 1; md_mask |= (1u << 3); }
                        }
                        else if (key == "scale") {
                            if (sc.peek() == '[') {
                                sc.read_nullable_vec2(d_sx, d_sy, d_has_sx, d_has_sy);
                                if (d_has_sx) md_mask |= (1u << 4);
                                if (d_has_sy) md_mask |= (1u << 5);
                            } else if (sc.peek() == 'n') {
                                sc.skip_value();
                            } else {
                                pscale = sc.read_number(); phas_scale = 1;
                                d_sx = d_sy = pscale; d_has_sx = d_has_sy = 1;
                                md_mask |= (1u << 4) | (1u << 5);
                            }
                        }
                        else if (key == "opacity") {
                            if (sc.peek() == 'n') sc.skip_value();
                            else { popac = sc.read_number(); phas_opac = 1; md_mask |= (1u << 7); }
                        }
                        else if (key == "justThisTile") pjust = sc.read_bool() ? 1 : 0;
                        else if (key == "editorOnly") pedit = sc.read_bool() ? 1 : 0;
                        else if (key == "stickToFloors") { pstick = sc.read_bool() ? 1 : 0; phas_stick = 1; }
                        else if (key == "gapLength") { mgap_len = std::max(0, static_cast<int32_t>(std::llround(sc.read_number()))); }
                        else if (key == "trackColor") { sc.read_string(val_str); c_col = parse_hex_color(val_str.data(), val_str.size(), c_col); c_has_col = 1;
                                                         so_col = c_col; so_has_col = 1; }
                        else if (key == "trackStyle") { sc.read_string(val_str); c_style = parse_track_style(val_str); c_has_style = 1;
                                                        so_style_str = val_str; so_has_style_str = 1; }
                        else if (key == "floorIconOutlines") { c_outline = sc.read_bool() ? 1 : 0; c_has_outline = 1; }
                        else if (key == "hideTileIcon") { h_icon = sc.read_bool() ? 1 : 0; h_has_icon = 1; }
                        else if (key == "hideJudgment") { h_judge = sc.read_bool() ? 1 : 0; }
                        else if (key == "relativeToPrev") { /* HORB0077：SetPlanetRotation 无此字段，保留吞值为兼容旧谱 */ (void)sc.read_bool(); }
                        else if (key == "easeParts") pr_parts = static_cast<int32_t>(std::llround(sc.read_number()));
                        else if (key == "easePartBehavior") { sc.read_string(val_str); pr_behavior = (val_str == "Repeat") ? 1 : 0; }
                        else if (key == "startTile") sc.read_tile_ref(st_off, st_rel);
                        else if (key == "endTile") sc.read_tile_ref(en_off, en_rel);
                        else if (key == "startColor") { sc.read_string(val_str); fl_scol = parse_hex_color(val_str.data(), val_str.size(), fl_scol); }
                        else if (key == "endColor") { sc.read_string(val_str); fl_ecol = parse_hex_color(val_str.data(), val_str.size(), fl_ecol); }
                        else if (key == "color") {
                            if (sc.peek() == '{') {
                                // SetParticle 的 color 是 Unity MinMaxGradient 对象（不是字符串）
                                uint32_t gc = ev_col;
                                if (read_gradient(gc, spc_alpha)) { ev_col = gc; spc_col = 1; }
                            } else {
                                sc.read_string(val_str); ev_col = parse_hex_color(val_str.data(), val_str.size(), ev_col); md_mask |= (1u << 6);
                            }
                        }
                        else if (key == "bgImage") {
                            sc.read_string(val_str); bg_has_img = val_str.empty() ? 0 : 1;
                            bg_img_name = val_str;
                        }
                        else if (key == "imageColor") {
                            sc.read_string(val_str);
                            bg_img_col = parse_hex_color(val_str.data(), val_str.size(), bg_img_col);
                        }
                        else if (key == "bgDisplayMode") {
                            sc.read_string(val_str);
                            bg_mode = (val_str == "Unscaled") ? 1 : (val_str == "Tiled") ? 2 : 0;
                        }
                        else if (key == "lockRot") bg_lock = sc.read_bool() ? 1 : 0;
                        else if (key == "loopBG") bg_loop = sc.read_bool() ? 1 : 0;
                        else if (key == "scalingRatio") bg_scaling = static_cast<float>(sc.read_number() / 100.0);
                        else if (key == "startOpacity") fl_sop = sc.read_number();
                        else if (key == "endOpacity") fl_eop = sc.read_number();
                        else if (key == "plane") { sc.read_string(val_str); fl_plane = (val_str == "Background") ? 0 : 1; }
                        else if (key == "targetType") { sc.read_string(val_str); f_target_type = (val_str == "Decoration") ? 1 : 0; }
                        else if (key == "decorationTag") sc.read_string(f_deco_tag);
                        else if (key == "strength") sh_str = sc.read_number();
                        else if (key == "intensity") { ev_int = sc.read_number(); has_ev_int = true; }
                        else if (key == "fadeOut") sh_fade = sc.read_bool() ? 1 : 0;
                        else if (key == "enabled") {
                            bl_en = sc.read_bool() ? 1 : 0;
                            fps_en = bl_en;   // 同一字段，SetFrameRate 也用它
                        }
                        else if (key == "disableOthers") f_dis_others = sc.read_bool() ? 1 : 0;
                        else if (key == "filter") {
                            sc.read_string(val_str);
                            f_type = parse_filter_type(val_str);
                            f_tilt_shift_hole = (val_str.find("Tilt_Shift_Hole") != std::string::npos ||
                                                 val_str.find("TiltShiftHole") != std::string::npos) ? 1 :
                                                (val_str.find("Blur_Tilt_Shift_V") != std::string::npos ||
                                                 val_str.find("BlurTiltShift_V") != std::string::npos) ? 3 :
                                                (val_str.find("Blur_Tilt_Shift") != std::string::npos ||
                                                 val_str.find("BlurTiltShift") != std::string::npos) ? 2 : 0;
                            f_vintage = (val_str.find("Vintage") != std::string::npos) ? 1 : 0;
                            f_movie = (val_str.find("Blur_Movie") != std::string::npos) ? 1 : 0;
                            f_tvnoise = (val_str.find("Noise_TV") != std::string::npos ||
                                         val_str.find("TV_Noise") != std::string::npos) ? 1 : 0;
                        }
                        else if (key == "filterProperties") {
                            sc.read_string(val_str);
                            fp_raw = val_str;
                            // 形如 "\"filter_Radius\": 200000, \"filter_Factor\": 20000"
                            auto grab = [&](const char* name) -> double {
                                size_t p = val_str.find(name);
                                if (p == std::string::npos) return -1e9;
                                p += std::strlen(name);
                                while (p < val_str.size() && (val_str[p] == ' ' || val_str[p] == '"' || val_str[p] == ':')) ++p;
                                return std::atof(val_str.c_str() + p);
                            };
                            auto grab_signed = [&](const char* name) -> double {
                                size_t p = val_str.find(name);
                                if (p == std::string::npos) return -1e9;
                                p += std::strlen(name);
                                while (p < val_str.size() && (val_str[p] == ' ' || val_str[p] == '"' || val_str[p] == ':')) ++p;
                                return std::atof(val_str.c_str() + p);
                            };
                            // 6.399：精确键匹配 —— filter_Value 是 filter_Value1 / filter_Value2 的前缀，
                            //   grab() 的 find 会误抓到 "filter_Value1" 的数字。这里要求键名整体相等。
                            auto grab_exact = [&](const char* name) -> double {
                                std::string pat = std::string("\"") + name + "\"";
                                size_t p = val_str.find(pat);
                                if (p == std::string::npos) {
                                    size_t q = val_str.find(name);
                                    while (q != std::string::npos) {
                                        size_t r = q + std::strlen(name);
                                        if (r >= val_str.size() || (!std::isdigit(static_cast<unsigned char>(val_str[r])) && val_str[r] != '_')) {
                                            while (r < val_str.size() && (val_str[r] == ' ' || val_str[r] == ':' || val_str[r] == '"')) ++r;
                                            return std::atof(val_str.c_str() + r);
                                        }
                                        q = val_str.find(name, q + 1);
                                    }
                                    return -1e9;
                                }
                                p += pat.size();
                                while (p < val_str.size() && (val_str[p] == ' ' || val_str[p] == ':')) ++p;
                                return std::atof(val_str.c_str() + p);
                            };
                            fp_radius = grab("filter_Radius");
                            if (fp_radius < 0.0) fp_radius = grab("filter_Size");
                            fp_smooth = grab("filter_Smooth");
                            fp_intensity = grab_signed("filter_Intensity");
                            if (fp_intensity < -1e8) fp_intensity = grab_signed("filter_Fuzz");
                            // CameraFilterPack_Blur_Movie 的另外两个字段：Factor(float,%) 与 FastFilter(int)
                            fp_factor = grab("filter_Factor");
                            double fp_fast_d = grab("filter_FastFilter");
                            if (fp_fast_d >= 1.0) fp_fast = static_cast<int32_t>(fp_fast_d);
                            // CameraFilterPack_TV_Chromatical2：字段是 Aberration/Fade/ZoomFade/ZoomSpeed
                            // （见 il_all.txt 22504-22638 的 OnRenderImage：_Value=Aberration、Fade、
                            //  ZoomFade、ZoomSpeed，浮点字段在 ffxSetFilterAdvancedPlus 里统一 /100）
                            cp_aber = grab("filter_Aberration");
                            cp_fade = grab("filter_Fade");
                            cp_zoomfade = grab("filter_ZoomFade");
                            cp_zoomspeed = grab("filter_ZoomSpeed");
                            // 6.376：Color_Switching 只有一个 int 字段 filter_Color（0..5 的 swizzle 模式）
                            fp_color = grab_signed("filter_Color");
                            // 6.378：Colors_RgbClamp 的 8 个上下限（全名互不为前缀，grab_signed 精确即可）
                            fp_r0 = grab_signed("filter_Red_Start");
                            fp_r1 = grab_signed("filter_Red_End");
                            fp_g0 = grab_signed("filter_Green_Start");
                            fp_g1 = grab_signed("filter_Green_End");
                            fp_b0 = grab_signed("filter_Blue_Start");
                            fp_b1 = grab_signed("filter_Blue_End");
                            fp_s0 = grab_signed("filter_RGB_Start");
                            fp_s1 = grab_signed("filter_RGB_End");
                            // 6.379：EXTRA_Rotation（Rot 以度为单位直接进 shader，不 /100；Pos 是 0..100 百分比）
                            fp_rot = grab_signed("filter_Rotation");
                            fp_posx = grab_signed("filter_PositionX");
                            fp_posy = grab_signed("filter_PositionY");
                            // 6.376：EdgeEdge 三通道 Amplifier（组件字段 Red/Green/BlueAmplifier，float %）
                            if (f_type == FilterType::EdgeEdge) {
                                fp_amp_r = grab_signed("filter_RedAmplifier");
                                fp_amp_g = grab_signed("filter_GreenAmplifier");
                                fp_amp_b = grab_signed("filter_BlueAmplifier");
                            }
                            // 6.375：SuperComputer _AlphaHexa（组件字段，float %）
                            if (f_type == FilterType::SuperComputer) {
                                fp_sc_alpha = grab_signed("filter_AlphaHexa");
                            }
                            // 6.374：EarthQuake Speed/X/Y（组件字段 Speed/X/Y，float %；exact 防 filter_X 前缀误抓）
                            if (f_type == FilterType::EarthQuake) {
                                fp_eq_speed = grab_exact("filter_Speed");
                                fp_eq_x = grab_exact("filter_X");
                                fp_eq_y = grab_exact("filter_Y");
                            }
                            // 6.380：Distortion_Dissipation
                            fp_diss = grab_signed("filter_Dissipation");
                            // 6.431：Colors_Adjust_ColorRGB（四个字段名互不为前缀）
                            fp_car_r = grab_signed("filter_Red");
                            fp_car_g = grab_signed("filter_Green");
                            fp_car_b = grab_signed("filter_Blue");
                            fp_car_br = grab_signed("filter_Brightness");
                            // 6.435：真值证明 lerp 因子是 cb0[2].y = _Value = 组件 Alpha（Colors/Green_Mod/Value4 在类里是 private，谱面写不进去）
                            if (f_type == FilterType::ColorsDarkColor) fp_dc_col = grab_signed("filter_Alpha");
                            if (f_type == FilterType::ColorYUV) {
                                fp_yuv_y = grab_signed("filter__Y");
                                fp_yuv_u = grab_signed("filter__U");
                                fp_yuv_v = grab_signed("filter__V");
                            }
                            if (f_type == FilterType::DistortionHeat) fp_heat_dis = grab_signed("filter_Distortion");
                            if (f_type == FilterType::DistortionBigFace) {
                                fp_bf_size = grab_signed("filter__Size");
                                fp_bf_dis = grab_signed("filter_Distortion");
                            }
                            if (f_type == FilterType::FilmColorPerfection) fp_cp_gamma = grab_signed("filter_Gamma");
                            if (f_type == FilterType::DistortionLens) {
                                fp_lens_cx = grab_signed("filter_CenterX");
                                fp_lens_cy = grab_signed("filter_CenterY");
                                fp_lens_dis = grab_signed("filter_Distortion");
                            }
                            if (f_type == FilterType::FXSpot) fp_spot_r = grab_signed("filter_Radius");
                            if (f_type == FilterType::DistortionFlush) fp_flush_value = grab_signed("filter_Value");
                            if (f_type == FilterType::FXDotCircle) fp_dotc_n = grab_signed("filter_Value");
                            if (f_type == FilterType::FlyVision) {
                                fp_fly_dist = grab_signed("filter_Distortion");
                                fp_fly_fade = grab_signed("filter_Fade");
                                fp_fly_zoom = grab_signed("filter_Zoom");
                            }
                            // 6.449：FX_ZebraColor —— _Value 是 public 字段（.ctor 3）；IL 未写 _Distortion
                            if (f_type == FilterType::FXZebraColor) fp_zebra_value = grab_signed("filter_Value");
                            // 6.450/6.451：TV_WideScreenCircle/HV —— filter_Size（.ctor 55）/ filter_Smooth（.ctor 1）
                            if (f_type == FilterType::WideScreenCircle || f_type == FilterType::WideScreenHV) {
                                fp_vig_size = grab_signed("filter_Size");
                                fp_smooth = grab_signed("filter_Smooth");
                            }
                            // 6.452：Vision_Tunnel —— _Value(.ctor .60) / _Value2(.40) / _Value3=Intensity(1)
                            if (f_type == FilterType::VisionTunnel) {
                                fp_tun_val = grab_signed("filter_Value");
                                fp_tun_val2 = grab_signed("filter_Value2");
                                fp_tun_int = grab_signed("filter_Intensity");
                            }
                            if (f_type == FilterType::ColorsHSV) {
                                fp_hsv_h = grab_signed("filter__HueShift");
                                fp_hsv_s = grab_signed("filter__Saturation");
                                fp_hsv_v = grab_signed("filter__ValueBrightness");
                            }
                            // 6.433：Color_RGB 的 filter_ColorRGB 是 "RRGGBB" 十六进制串
                            if (f_type == FilterType::ColorRGBMul) {
                                size_t pc = val_str.find("filter_ColorRGB");
                                if (pc != std::string::npos) {
                                    size_t q = val_str.find('"', val_str.find(':', pc));
                                    if (q != std::string::npos) {
                                        size_t q2 = val_str.find('"', q + 1);
                                        if (q2 != std::string::npos && q2 > q + 1) {
                                            std::string hexs = val_str.substr(q + 1, q2 - q - 1);
                                            if (hexs.size() >= 6)
                                                fp_rgbcol = static_cast<uint32_t>(std::strtoul(hexs.substr(0, 6).c_str(), nullptr, 16));
                                        }
                                    }
                                }
                            }
                            // 6.381：Colors_Adjust_FullColors（12 个字段，名字互不为前缀）
                            fp_rr = grab_signed("filter_Red_R");
                            fp_rg = grab_signed("filter_Red_G");
                            fp_rb = grab_signed("filter_Red_B");
                            fp_gr = grab_signed("filter_Green_R");
                            fp_gg = grab_signed("filter_Green_G");
                            fp_gb = grab_signed("filter_Green_B");
                            fp_br = grab_signed("filter_Blue_R");
                            fp_bg = grab_signed("filter_Blue_G");
                            fp_bb = grab_signed("filter_Blue_B");
                            fp_cr = grab_signed("filter_Red_Constant");
                            fp_cg = grab_signed("filter_Green_Constant");
                            fp_cb = grab_signed("filter_Blue_Constant");
                            // 6.382：Gradients_ElectricGradient（Switch/Fade 不 /100）
                            fp_sw = grab_signed("filter_Switch");
                            fp_fd = grab_signed("filter_Fade");
                            // 6.398：CameraFilterPack_Colors_Brightness 的谱面键是 **filter__Brightness**
                            //   （双下划线：组件字段名 `_Brightness`，前缀 filter_ + 字段名）。
                            //   单下划线版本一起兼容。
                            {
                                double b = grab("filter__Brightness");
                                if (b < 0.0) b = grab("filter_Brightness");
                                if (b >= 0.0) cp_bright = b;
                            }
                            // 6.399：Colors_BleachBypass 只有一个 filter_Value
                            {
                                double bv = grab_exact("filter_Value");
                                if (bv > -1e8) cp_bleach = bv;
                            }
                            // 6.415：Edge_Sigmoid 只有一个 filter_Gain
                            {
                                double gv = grab_exact("filter_Gain");
                                if (gv > -1e8) cp_edge_gain = gv;
                            }
                            // 6.416：TV_Rgb 只有一个 filter_Distortion（cell = 6*Distortion 像素）
                            {
                                double dv = grab_exact("filter_Distortion");
                                if (dv > -1e8) cp_tvrgb_dist = dv;
                            }
                            // 6.420：FX_8bits_gb 只有一个 filter_Brightness（IL：0 → 0.001）
                            {
                                double bv2 = grab_exact("filter_Brightness");
                                if (bv2 > -1e8) cp_gb_bright = bv2;
                            }
                            // 6.421：Drawing_Toon 的 filter_Threshold / filter_DotSize
                            {
                                double tv1 = grab_exact("filter_Threshold");
                                if (tv1 > -1e8) cp_toon_thr = tv1;
                                double tv2 = grab_exact("filter_DotSize");
                                if (tv2 > -1e8) cp_toon_dot = tv2;
                            }
                            // 6.422：Drawing_Comics 的 filter_DotSize
                            {
                                double cv1 = grab_exact("filter_DotSize");
                                if (cv1 > -1e8) cp_comics_dot = cv1;
                            }
                            // 6.426：FX_Scan 的 filter_Size / filter_Speed
                            {
                                double sv1 = grab_exact("filter_Size");
                                if (sv1 > -1e8) cp_scan_size = sv1;
                                double sv2 = grab_exact("filter_Speed");
                                if (sv2 > -1e8) cp_scan_speed = sv2;
                            }
                            // 6.427：Colors_Threshold 的 filter_Threshold
                            {
                                double tv1 = grab_exact("filter_Threshold");
                                if (tv1 > -1e8) cp_cthr = tv1;
                            }
                            // 6.430：Colors_NewPosterize 的 filter_Gamma / filter_Colors / filter_Green_Mod
                            //   6.533：IL 里 Colors 是 **Float=11**（不是 int）⇒ 按浮点读、不取整（keymap_audit §3.2）
                            {
                                double nv1 = grab_exact("filter_Gamma");
                                if (nv1 > -1e8) cp_np_gamma = nv1;
                                double nv2 = grab_exact("filter_Colors");
                                if (nv2 > -1e8) cp_np_colors = nv2;
                                double nv3 = grab_exact("filter_Green_Mod");
                                if (nv3 > -1e8) cp_np_green = nv3;
                            }
                            // 6.425：FX_Grid 的 filter_Distortion
                            {
                                double gv1 = grab_exact("filter_Distortion");
                                if (gv1 > -1e8) cp_fxgrid_s = gv1;
                            }
                            // 6.423：Drawing_Lines 的 filter_Number / filter_Random
                            //   6.533：IL 里 Number 是 **Float=1**（不是 int）⇒ 按浮点读（keymap_audit §3.2）
                            {
                                double lv1 = grab_exact("filter_Number");
                                if (lv1 > -1e8) cp_lines_s = lv1;
                                double lv2 = grab_exact("filter_Random");
                                if (lv2 > -1e8) cp_lines_p = lv2;
                            }
                            {
                                double mx = grab("filter_MovX");
                                double my = grab("filter_MovY");
                                if (mx >= 0.0) cp_movx = mx / 100.0;
                                if (my >= 0.0) cp_movy = my / 100.0;
                            }
                            // CameraFilterPack_Colors_HUE_Rotate：唯一参数是 Speed（% 原始值），
                            // shader 里角度 = _TimeX * _Speed（hue_1.asm）。复用到 cp_zoomspeed 承载。
                            if (f_type == FilterType::HueRotate && cp_zoomspeed < 0.0)
                                cp_zoomspeed = grab("filter_Speed");
                            // Noise_TV_3：filter_Fade 是 filter_Fade_Additive / _Fade_Distortion 的前缀，
                            // 这里要求名字后面不能紧跟 '_'，否则会抓成 Additive 那一项
                            auto grab2 = [&](const char* name) -> double {
                                const size_t nl = std::strlen(name);
                                size_t p = val_str.find(name);
                                while (p != std::string::npos) {
                                    const size_t q = p + nl;
                                    if (q >= val_str.size() || val_str[q] != '_') break;
                                    p = val_str.find(name, q);
                                }
                                // 2026-12-17：未找到返回 -9999（哨兵），不能用 -1 —— Fade 合法值含 -100，
                                //   而 vfx 侧用 (> -9000) 判「props 里有这一项」。返回 -1 会让「无 props」的
                                //   Noise_TV_3 被当成 Fade=-1% ⇒ 整屏雪花（单滤镜谱实测 MAE 99）。
                                if (p == std::string::npos) return -9999.0;
                                size_t q = p + nl;
                                while (q < val_str.size() && (val_str[q] == ' ' || val_str[q] == '"' || val_str[q] == ':')) ++q;
                                return std::atof(val_str.c_str() + q);
                            };
                            tv_fade = grab2("filter_Fade");
                            tv_add = grab2("filter_Fade_Additive");
                            tv_dist = grab2("filter_Fade_Distortion");
                            // 6.411：Distortion_Flag 的 filter_Distortion（%）
                            if (f_type == FilterType::DistortionFlag) {
                                double d0 = grab2("filter_Distortion");
                                if (d0 > -9000.0) cp_fade = d0;
                            }
                            // 6.410：TV_VHS 的四个 % 字段（Cryptage/Parasite/Calibrage/WhiteParasite）
                            if (f_type == FilterType::TVVhs) {
                                double v1 = grab2("filter_Cryptage");
                                double v2 = grab2("filter_Parasite");
                                double v3 = grab2("filter_Calibrage");
                                double v4 = grab2("filter_WhiteParasite");
                                if (v1 > -1e8) cp_fade = v1;       // Cryptage
                                if (v2 > -1e8) cp_aber = v2;       // Parasite
                                if (v3 > -1e8) cp_zoomfade = v3;   // Calibrage
                                if (v4 > -1e8) cp_zoomspeed = v4;  // WhiteParasite
                            }
                            // 6.413：TV_Noise 的 filter_Fade（%）
                            if (f_type == FilterType::TVNoise) {
                                double f1 = grab2("filter_Fade");
                                if (f1 > -9000.0) cp_fade = f1;
                            }
                            // 6.412：Distortion_Dream2 的 filter_Distortion / filter_Speed（%，运行时 /100；组件 ctor D=6←600、Speed=5←500）
                            if (f_type == FilterType::DistortionDream2) {
                                double d2 = grab2("filter_Distortion");
                                if (d2 > -9000.0) cp_fade = d2;
                                double s2 = grab2("filter_Speed");
                                if (s2 > -9000.0) cp_zoomfade = s2;
                            }
                            // 6.409：Distortion_Dream 的 filter_Distortion（%，组件 .ctor 默认 1.0）
                            if (f_type == FilterType::DistortionDream) {
                                double d = grab2("filter_Distortion");
                                if (d > -1e8) cp_fade = d;
                            }
                            if (f_type == FilterType::PlanetMars) {
                                cp_fade = grab2("filter_Fade");
                                tv_dist = grab2("filter_Distortion");
                            }
                            if (f_type == FilterType::BrightContrastSat) {
                                double b = grab("filter_Brightness");
                                double s = grab("filter_Saturation");
                                double c = grab("filter_Contrast");
                                // 2026-12-17：原版无 props 的 BCS 帧整屏 0.5 灰 ⇒ bcs_1.asm 的 C 缺省为 0；
                                //   传 -9999 哨兵让 vfx 走 B=S=C=0 的缺省（之前 200/150/150 是猜的）
                                cp_aber = (b >= 0.0) ? b : -9999.0;
                                cp_fade = (s >= 0.0) ? s : -9999.0;
                                cp_zoomfade = (c >= 0.0) ? c : -9999.0;
                            }
                            if (f_type == FilterType::Waves) {
                                fp_wave_int = grab2("filter_WaveIntensity");
                            }
                            if (f_type == FilterType::Pixelate) {
                                // 6.533：IL 里 `_Pixelisation` 是 **Float=8**（不是 int）⇒ 按浮点读（keymap_audit §3.2）
                                fp_pix = grab2("filter__Pixelisation");
                            }
                            if (f_type == FilterType::Glitch) {
                                // 6.533：FX_Glitch1 的 IL 字段是 `Glitch`（无前导下划线）⇒ 事件键 `filter_Glitch`。
                                //   旧代码主读 `filter__Glitch`（双下划线）永远命中失败，只剩 `filter_Distortion` 兜底。
                                //   真值：ctor_il_dump.txt TYPE `CameraFilterPack_FX_Glitch1`：`Glitch Float = 1`。
                                //   保留旧键作历史谱兼容回退（原版字段不会产生这些键）。
                                double g3 = grab2("filter_Glitch");
                                if (g3 < -9000.0) g3 = grab2("filter__Glitch");
                                if (g3 < -9000.0) g3 = grab2("filter_Distortion");
                                if (g3 > -9000.0) fp_glitch_adv = g3;
                            }
                            if (f_type == FilterType::VHS && f_vintage) {
                                double vd = grab2("filter_Distortion");
                                if (vd > -9000.0) ev_int = vd;
                                // 6.533：原来是 cp_zoomfade = −100 当哨兵，现在只置标志位
                                cp_vintage = 1;
                            }
                            if (f_type == FilterType::BlurHole && f_tilt_shift_hole == 1) {
                                double amt = grab2("filter_Amount");
                                double ff = grab2("filter_FastFilter");
                                double sm = grab2("filter_Smooth");
                                double sz = grab2("filter_Size");
                                double px_v = grab2("filter_PositionX");
                                double py_v = grab2("filter_PositionY");
                                if (amt < -9000.0) amt = 300.0;
                                if (ff < -9000.0) ff = 8.0;
                                if (sm < -9000.0) sm = 50.0;
                                if (sz < -9000.0) sz = 20.0;
                                if (px_v < -9000.0) px_v = 50.0;
                                if (py_v < -9000.0) py_v = 50.0;
                                fp_radius = amt * std::max(1.0, std::floor(ff + 0.5));
                                fp_factor = sz;
                                cp_aber = sm;
                                cp_movx = px_v / 100.0;
                                cp_movy = py_v / 100.0;
                                cp_fade = 100.0;
                                cp_hole = 1;   // 6.533：原 cp_zoomfade = −100 哨兵，改为显式标志
                            } else if (f_type == FilterType::BlurHole && (f_tilt_shift_hole == 2 || f_tilt_shift_hole == 3)) {
                                double amt = grab2("filter_Amount");
                                double ff = grab2("filter_FastFilter");
                                double sm = grab2("filter_Smooth");
                                double sz = grab2("filter_Size");
                                double pos_v = grab2("filter_Position");
                                if (amt < -9000.0) amt = 300.0;
                                if (ff < -9000.0) ff = 8.0;
                                if (sm < -9000.0) sm = 50.0;
                                if (sz < -9000.0) sz = 50.0;
                                if (pos_v < -9000.0) pos_v = 50.0;
                                fp_radius = amt * std::max(1.0, std::floor(ff + 0.5));
                                fp_factor = sz;
                                cp_aber = sm;
                                cp_movx = pos_v / 100.0;
                                cp_movy = pos_v / 100.0;
                                cp_fade = 100.0;
                                cp_hole = f_tilt_shift_hole;
                            } else if (f_type == FilterType::BlurHole) {
                                auto grab_exact = [&](const char* name) -> double {
                                    const size_t nl = std::strlen(name);
                                    size_t p = val_str.find(name);
                                    while (p != std::string::npos) {
                                        const size_t q = p + nl;
                                        if (q >= val_str.size() || (val_str[q] != '_' && !std::isalnum(static_cast<unsigned char>(val_str[q])))) break;
                                        p = val_str.find(name, q);
                                    }
                                    if (p == std::string::npos) return -1.0;
                                    size_t q = p + nl;
                                    while (q < val_str.size() && (val_str[q] == ' ' || val_str[q] == '"' || val_str[q] == ':')) ++q;
                                    return std::atof(val_str.c_str() + q);
                                };
                                double sz = grab_exact("filter_Size");
                                double rad = grab_exact("filter__Radius");
                                double spot = grab_exact("filter__SpotSize");
                                double cx = grab_exact("filter__CenterX");
                                double cy = grab_exact("filter__CenterY");
                                double ab = grab_exact("filter__AlphaBlur");
                                double abi = grab_exact("filter__AlphaBlurInside");
                                fp_radius = (sz >= 0.0) ? sz : 1000.0;
                                fp_factor = (rad >= 0.0) ? rad : 25.0;
                                cp_aber = (spot >= 0.0) ? spot : 100.0;
                                cp_movx = (cx >= 0.0) ? (cx / 100.0) : -1.0;   // 6.535：缺省交给 vfx ap()
                                cp_movy = (cy >= 0.0) ? (cy / 100.0) : -1.0;
                                cp_fade = (ab < -9000.0) ? -9999.0 : ab;   // 无 props 零效果
                                cp_zoomfade = (abi >= 0.0) ? abi : 0.0;
                            }
                            if (f_type == FilterType::OldMovie2) {
                                double fps = grab("filter_FramePerSecond");
                                double con = grab("filter_Contrast");
                                double brn = grab("filter_Burn");
                                double sc  = grab("filter_SceneCut");
                                double fd  = grab2("filter_Fade");
                                fp_radius = (fps >= 0.0) ? fps : 1500.0;
                                fp_factor = (con >= 0.0) ? con : 100.0;
                                cp_aber   = (brn >= 0.0) ? brn : 0.0;
                                cp_zoomfade = (sc >= 0.0) ? sc : 100.0;
                                cp_fade   = (fd < -9000.0) ? -9999.0 : fd;   // 无 props 时原版零效果（43871 B 帧 == 无滤镜基线）
                            }
                            if (f_type == FilterType::GradTherma || f_type == FilterType::GradNeon
                                || f_type == FilterType::GradAnsi || f_type == FilterType::GradDesert
                                || f_type == FilterType::GradFire || f_type == FilterType::GradHue
                                || f_type == FilterType::GradStripe || f_type == FilterType::GradTech) {
                                double sw = grab("filter_Switch");
                                double fd = grab2("filter_Fade");
                                cp_aber = (sw >= 0.0) ? sw : 100.0;
                                cp_fade = (fd < -9000.0) ? -9999.0 : fd;   // 同上
                            }
                            cp_noise = grab("filter_Noise");
                            // 6.403：Blur_Dithering2x2 —— Level（int）与 Distance（Vector2 数组）。
                            //   组件 IL：SetFloat("_Level", (float)Level)、SetVector("_Distance", (Vector4)Distance)；
                            //   .ctor：Level = 4、Distance = (30, 0)。
                            // 6.405：TV_Artefact —— filter_Fade/Colorisation/Parasite/Noise（均为 %）
                            //   组件 IL：SetFloat("_Colorisation"/"_Parasite"/"_Noise"/"Fade")，.ctor 四个参数缺省 1.0。
                            // 6.406：TV_Chromatical —— filter_Fade / filter_Intensity / filter_Speed（%）
                            //   IL：OnRenderImage 里 TimeX += dt*2、>100 归 0，再 SetFloat("_TimeX"/"Fade"/
                            //   "Intensity"/"Speed")。三个属性不在 m_PropInfo 里但实测生效（Fade=0 帧 ==
                            //   43871 B 无滤镜基线）。槽位复用：cp_fade=Fade、tv_fade=Intensity、tv_add=Speed。
                            // 6.407：TV_Distorted —— filter_Distortion（%）/ filter_RGB（直接值，.ctor 0.002）
                            // 6.408：FX_Glitch2 —— filter_Glitch（%，.ctor 1）
                            if (f_type == FilterType::FXGlitch2) {
                                double cg = grab("filter_Glitch");
                                if (cg > -1e8) cp_fade = cg;
                            }
                            if (f_type == FilterType::TVDistorted) {
                                double cd = grab("filter_Distortion");
                                double cr = grab("filter_RGB");
                                if (cd > -1e8) cp_fade = cd;
                                if (cr > -1e8) tv_fade = cr;
                            }
                            if (f_type == FilterType::TVChromatical) {
                                double cf = grab("filter_Fade");
                                double ci = grab("filter_Intensity");
                                double cs = grab("filter_Speed");
                                if (cf > -1e8) cp_fade = cf;
                                if (ci > -1e8) tv_fade = ci;
                                if (cs > -1e8) tv_add  = cs;
                            }
                            if (f_type == FilterType::TVArtefact) {
                                double fdv = grab("filter_Fade");
                                if (fdv > -1e8) cp_fade = fdv;
                                av_c = grab("filter_Colorisation");
                                av_p = grab("filter_Parasite");
                                av_n = grab("filter_Noise");
                            }
                            if (f_type == FilterType::BlurDither2x2 || f_type == FilterType::BlurNoise) {
                                double lv = grab("filter_Level");
                                if (lv >= 0.0) fp_smooth = lv;              // 复用：Level（→ FilterEvent.cp_smooth）
                                double dx = -1e9, dy = -1e9;
                                {
                                    size_t pp = val_str.find("filter_Distance");
                                    if (pp != std::string::npos) {
                                        size_t lb = val_str.find('[', pp);
                                        size_t rb = val_str.find(']', pp);
                                        if (lb != std::string::npos && rb != std::string::npos && rb > lb) {
                                            std::string inner = val_str.substr(lb + 1, rb - lb - 1);
                                            char* endp = nullptr;
                                            const char* c0 = inner.c_str();
                                            double v0 = std::strtod(c0, &endp);
                                            if (endp && endp != c0) {
                                                dx = v0;
                                                if (*endp != '\0') {
                                                    double v1 = std::strtod(endp + 1, &endp);
                                                    dy = v1;
                                                }
                                            }
                                        }
                                    }
                                }
                                if (dx > -1e8) fp_radius = dx;              // 复用：Distance.x（→ cp_radius，像素）
                                if (dy > -1e8) fp_factor = dy;              // 复用：Distance.y（→ cp_factor，像素）
                            }
                            if (f_type == FilterType::Rain) {
                                double rf = grab_signed("filter_Fade");
                                if (rf > -1e8) cp_fade = rf;
                                double ri = grab_signed("filter_Intensity");
                                if (ri > -1e8) { ev_int = ri; has_ev_int = true; }
                                double rd = grab_signed("filter_DirectionX");
                                if (rd > -1e8) fp_smooth = rd;
                                double rs = grab_signed("filter_Size");
                                if (rs > -1e8) fp_radius = rs;
                                double rsp = grab_signed("filter_Speed");
                                if (rsp > -1e8) fp_factor = rsp;
                            }
                            // Glow 家族（HORB0038）：Amount 是像素量（不 /100），其余是 %
                            if (f_type == FilterType::Glow || f_type == FilterType::GlowColor) {
                                gp_amount = grab("filter_Amount");
                                gp_thr    = grab("filter_Threshold");
                                gp_prec   = grab("filter_Precision");
                                gp_int    = grab("filter_Intensity");
                                size_t pc = val_str.find("filter_GlowColor");
                                if (pc != std::string::npos) {
                                    size_t q = val_str.find('"', val_str.find(':', pc));
                                    if (q != std::string::npos) {
                                        size_t q2 = val_str.find('"', q + 1);
                                        if (q2 != std::string::npos && q2 > q + 1) {
                                            std::string hexs = val_str.substr(q + 1, q2 - q - 1);
                                            if (hexs.size() >= 6)
                                                gp_rgb = static_cast<uint32_t>(std::strtoul(hexs.substr(0, 6).c_str(), nullptr, 16));
                                        }
                                    }
                                }
                            }
                        }
                        else if (key == "tile") {
                            uint8_t hx = 0, hy = 0;
                            double tx = 1.0, ty = 1.0;
                            sc.read_nullable_vec2(tx, ty, hx, hy);
                            if (hx) st_x = tx;
                            if (hy) st_y = ty;
                        }
                        else if (key == "threshold") bl_thresh = sc.read_number();
                        else if (key == "trackAnimation") { an_ap = read_anim_type(sc, val_str); an_has_ap = 1; }
                        else if (key == "trackDisappearAnimation") { an_dp = read_anim_type(sc, val_str); an_has_dp = 1; }
                        else if (key == "beatsAhead") an_ba = sc.read_number();
                        else if (key == "beatsBehind") an_bb = sc.read_number();
                        else if (key == "secondaryTrackColor") { sc.read_string(val_str); cs_c2 = parse_hex_color(val_str.data(), val_str.size(), cs_c2); cs_has_c2 = 1;
                                                                  so_col2 = cs_c2; so_has_col2 = 1; }
                        else if (key == "trackColorType") { sc.read_string(val_str); cs_type = parse_track_color_type(val_str); cs_has_type = 1;
                                                            so_coltype_str = val_str; so_has_coltype_str = 1; }
                        else if (key == "trackColorPulse") { sc.read_string(val_str); cs_pulse = (val_str == "Forward") ? 1 : (val_str == "Backward" ? 2 : 0); cs_has_pulse = 1; }
                        else if (key == "trackPulseLength") { cs_plen = sc.read_number(); cs_has_plen = 1; }
                        else if (key == "trackColorAnimDuration") { cs_dur = sc.read_number(); cs_has_dur = 1;
                                                                    so_anim = cs_dur; so_has_anim = 1; }
                        // 原版 scnGame L420-440：trackTexture 是相对谱面目录的贴图路径，
                        // 空串 = 恢复默认砖面；trackTextureScale 只在有自定义贴图时生效。
                        else if (key == "trackTexture") { sc.read_string(cs_tex); cs_has_tex = 1; }
                        else if (key == "trackTextureScale") { cs_txs = sc.read_number(); cs_has_txs = 1; }
                        else if (key == "trackGlowIntensity") { cs_glow = sc.read_number(); cs_has_glow = 1; }
                        else if (key == "disabled") {
                            // 原版事件的 disabled 表：字段虽然写在 JSON 里，但标记为禁用就不该生效
                            if (sc.next() == '{') {
                                while (true) {
                                    sc.skip_ws();
                                    const int dch = sc.peek();
                                    if (dch < 0 || dch == '}') { sc.next(); break; }
                                    if (dch != '"') { sc.next(); continue; }
                                    sc.read_string(val_str);
                                    sc.skip_ws_only();
                                    if (sc.peek() == ':') sc.next();
                                    sc.skip_ws_only();
                                    if (sc.read_bool()) {
                                        if (val_str == "trackAnimation") dis_ap = 1;
                                        else if (val_str == "trackDisappearAnimation") dis_dp = 1;
                                        else if (val_str == "trackTexture") dis_tex = 1;
                                        else if (val_str == "trackTextureScale") dis_txs = 1;
                                        else if (val_str == "trackGlowIntensity") cs_has_glow = 0;
                                        else if (val_str == "relativeTo") cam_dis_rel = 1;
                                        else if (val_str == "position") cam_dis_pos = 1;
                                        else if (val_str == "rotation") cam_dis_rot = 1;
                                        else if (val_str == "zoom") cam_dis_zoom = 1;
                                    }
                                }
                            } else {
                                sc.skip_value();
                            }
                        }
                        else if (key == "targetPlanet") {
                            sc.read_string(val_str);
                            if (val_str == "FirePlanet") sp_target = 1;
                            else if (val_str == "IcePlanet") sp_target = 2;
                            else if (val_str == "GreenPlanet") sp_target = 3;
                            else sp_target = 0;
                        }
                        else if (key == "relativeTo") {
                            if (sc.peek() == '"') {
                                sc.read_string(val_str);
                                cam_rel = parse_rel_to(val_str);
                            } else {
                                sc.skip_value(); // PositionTrack's relativeTo is [0, "ThisTile"]
                            }
                        }
                        else if (key == "zoom") {
                            if (sc.peek() == 'n') sc.skip_value();
                            else { cam_zoom = sc.read_number(); has_zoom = 1; }
                        }
                        else if (key == "ease") { sc.read_string(val_str); cam_ease = parse_ease(val_str); }
                        else if (key == "minVfxOnly") cam_min_vfx = sc.read_bool() ? 1 : 0;
                        // ---- 2.9 新事件字段 ----
                        else if (key == "scroll") {
                            sc.read_nullable_vec2(sc_x, sc_y, sc_has_x, sc_has_y);
                        }
                        else if (key == "taps") { tap_cnt = static_cast<int32_t>(sc.read_int()); }
                        else if (key == "tileOffset") { chk_off = static_cast<int32_t>(sc.read_int()); }
                        else if (key == "hitsound") {
                            if (sc.peek() == '"') sc.read_string(snd_hitsound);
                            else { snd_hitsound = std::to_string(sc.read_int()); }
                        }
                        else if (key == "hitsoundVolume") { snd_vol = sc.read_number(); }
                        // SRC: ffxSetHitsound.cs:22 `gameSound = (GameSound)evnt["gameSound"]`（Hitsound / Midspin）
                        else if (key == "gameSound") { if (sc.peek() == '"') { sc.read_string(val_str); snd_game_sound = (val_str == "Midspin") ? 1 : 0; } else sc.skip_value(); }
                        else if (key == "holdStartSound") sc.read_string(hold_start);
                        else if (key == "holdLoopSound") sc.read_string(hold_loop);
                        else if (key == "holdEndSound") sc.read_string(hold_end);
                        else if (key == "holdMidSound") sc.read_string(hold_mid);
                        else if (key == "holdMidSoundType") sc.read_string(hold_mid_type);
                        else if (key == "holdMidSoundDelay") hold_mid_delay = sc.read_number();
                        else if (key == "holdMidSoundTimingRelativeTo") sc.read_string(hold_mid_rel);
                        else if (key == "holdSoundVolume") hold_vol = sc.read_number();
                        else if (key == "landingAnimation") hold_landing_anim = sc.read_bool() ? 1 : 0;
                        else if (key == "perfectTag") sc.read_string(cond_p);
                        else if (key == "earlyPerfectTag") sc.read_string(cond_e);
                        else if (key == "latePerfectTag") sc.read_string(cond_l);
                        else if (key == "veryEarlyTag") sc.read_string(cond_ve);
                        else if (key == "veryLateTag") sc.read_string(cond_vl);
                        else if (key == "tooEarlyTag") sc.read_string(cond_te);
                        else if (key == "tooLateTag") sc.read_string(cond_tl);
                        else if (key == "missTag") sc.read_string(cond_miss);
                        else if (key == "lossTag") sc.read_string(cond_loss);
                        else if (key == "onCheckpointTag") sc.read_string(cond_oncp);
                        else if (key == "hitTag") sc.read_string(cond_hit);
                        else if (key == "barelyTag") sc.read_string(cond_barely);
                        else if (key == "targetEventTag") sc.read_string(in_tag);
                        else if (key == "ignoreInput") { in_ignore = sc.read_bool(); }
                        else if (key == "target") {
                            // 原版 InputEventTarget：Any/Action1/Action2/Confirm/Up/Down/Left/Right
                            sc.read_string(val_str);
                            in_target = static_cast<uint8_t>(val_str == "Action1" ? 1 :
                                                             val_str == "Action2" ? 2 :
                                                             val_str == "Confirm" ? 3 :
                                                             val_str == "Up" ? 4 :
                                                             val_str == "Down" ? 5 :
                                                             val_str == "Left" ? 6 :
                                                             val_str == "Right" ? 7 : 0);
                        }
                        else if (key == "state") {
                            // 原版 InputEventState：Down=0, Up=1
                            sc.read_string(val_str);
                            in_state = static_cast<uint8_t>(val_str == "Up" ? 1 : 0);
                        }
                        else if (key == "icon") { sc.read_string(val_str); fi_icon = parse_floor_icon(val_str); }
                        else if (key == "iconFlipped") fi_flip = sc.read_bool() ? 1 : 0;
                        else if (key == "iconGray") fi_gray = sc.read_bool() ? 1 : 0;
                        else if (key == "iconAngle") fi_angle = sc.read_number();
                        else if (key == "length") { dim_len = sc.read_number(); dim_has_len = 1.0; }
                        else if (key == "width") { dim_wid = sc.read_number(); dim_has_wid = 1.0; }
                        else if (key == "pitch") snd_pitch = sc.read_number();
                        else if (key == "playDuration") snd_dur = sc.read_number();
                        else if (key == "offset") snd_off = sc.read_number();
                        // SRC ffxSetDefaultText.cs:166 / ffxSetTextPlus.cs —— 文本字段走
                        //   GetStringLocalized（只替换第一个 [[key]]，见 ADOFAI\LevelEvent.cs:140+）
                        else if (key == "levelTitleText") { sc.read_string(hud_title); hud_title = ho::get_string_localized(hud_title); hud_has_title = 1; }
                        else if (key == "decText") { sc.read_string(dec_text_val); dec_text_val = ho::get_string_localized(dec_text_val); }
                        else if (key == "defaultTextColor") { sc.read_string(val_str); hud_col = parse_hex_color(val_str.data(), val_str.size(), hud_col); hud_has_col = 1; }
                        // SRC: ffxSetDefaultText.cs:162-171 —— 阴影色 / 标题位置（画布像素偏移）/ 结算文案
                        else if (key == "defaultTextShadowColor") { sc.read_string(val_str); hud_shadow = parse_hex_color(val_str.data(), val_str.size(), hud_shadow); hud_has_shadow = 1; }
                        else if (key == "levelTitlePosition") {
                            double hx_ = 0.0, hy_ = 0.0; uint8_t ghx = 0, ghy = 0;
                            sc.read_nullable_vec2(hx_, hy_, ghx, ghy);
                            if (ghx) { hud_px = hx_; hud_has_pos = 1; }
                            if (ghy) hud_py = hy_;
                        }
                        else if (key == "congratsText") sc.read_string(hud_congrats);
                        else if (key == "perfectText") sc.read_string(hud_perfect);
                        // ---- SetObject（SRC: ffxSetObjectPlus.cs:249-282）----
                        else if (key == "planetColor") { sc.read_string(val_str); so_pcol = parse_hex_color(val_str.data(), val_str.size(), so_pcol); so_has_pcol = 1; }
                        else if (key == "planetTailColor") { sc.read_string(val_str); so_pcol2 = parse_hex_color(val_str.data(), val_str.size(), so_pcol2); so_has_pcol2 = 1; }
                        else if (key == "trackAngle") { so_angle = sc.read_number(); so_has_angle = 1; }
                        else if (key == "trackOpacity") { so_opac = sc.read_number() / 100.0; so_has_opac = 1; }
                        else if (key == "trackIcon") { sc.read_string(val_str); so_icon = parse_floor_icon(val_str); so_has_icon = 1; }
                        else if (key == "trackIconAngle") { so_icon_angle = sc.read_number(); so_has_icon_angle = 1; }
                        else if (key == "trackIconFlipped") { so_icon_flip = sc.read_bool() ? 1 : 0; so_has_icon_flip = 1; }
                        else if (key == "trackRedSwirl") { so_red_swirl = sc.read_bool() ? 1 : 0; so_has_red_swirl = 1; }
                        else if (key == "trackGraySetSpeedIcon") { so_gray_ss = sc.read_bool() ? 1 : 0; so_has_gray_ss = 1; }
                        else if (key == "trackGlowEnabled") { so_glow_en = sc.read_bool() ? 1 : 0; so_has_glow_en = 1; }
                        else if (key == "trackGlowColor") { sc.read_string(val_str); so_glow_col = parse_hex_color(val_str.data(), val_str.size(), so_glow_col); so_has_glow_col = 1; }
                        else if (key == "trackIconOutlines") { so_outline = sc.read_bool() ? 1 : 0; so_has_outline = 1; }
                        else if (key == "syncFloorDepth") { so_sync_depth = sc.read_bool() ? 1 : 0; so_has_sync_depth = 1; }
                        else if (key == "method" || key == "component" || key == "properties") sc.read_string(val_str);
                        else if (key == "frameRate") fps_val = sc.read_number();
                        else sc.skip_value();
                    }

                    if (!ev_active) continue;
                    if (et == "Twirl") {
                        ho::events::store_twirl(T);
                    } else if (et == "SetSpeed") {
                        ho::events::store_set_speed(T);
                    } else if (et == "MultiPlanet") {
                        ho::events::store_multi_planet(T);
                    } else if (et == "Pause") {
                        ho::events::store_pause(T);
                    } else if (et == "Hold") {
                        ho::events::store_hold(T);
                    } else if (et == "PositionTrack") {
                        ho::events::store_position_track(T);
                    } else if (et == "ColorTrack") {
                        ho::events::store_color_track(T);
                    } else if (et == "Hide") {
                        ho::events::store_hide(T);
                    } else if (et == "MoveCamera") {
                        // disabled 表（6.655）：禁用即"没写"，原版按 false 处理
                        if (cam_dis_rel) cam_rel = CamRelativeTo::Unset;
                        if (cam_dis_pos) has_pos = 0;
                        if (cam_dis_rot) has_rot = 0;
                        if (cam_dis_zoom) has_zoom = 0;
                        ho::events::store_move_camera(T);
                    } else if (et == "Flash") {
                        ho::events::store_flash(T);
                    } else if (et == "ShakeScreen") {
                        ho::events::store_shake_screen(T);
                    } else if (et == "CustomBackground") {
                        ho::events::store_custom_background(T);
                    } else if (et == "Bloom") {
                        ho::events::store_bloom(T);
                    } else if (et == "SetFrameRate") {
                        ho::events::store_set_frame_rate(T);
                    } else if (et == "ScalePlanets") {
                        ho::events::store_scale_planets(T);
                    } else if (et == "ScaleRadius") {
                        ho::events::store_scale_radius(T);
                    } else if (et == "SetParticle") {
                        ho::events::store_set_particle(T);
                    } else if (et == "EmitParticle") {
                        ho::events::store_emit_particle(T);
                    } else if (et == "MoveTrack") {
                        ho::events::store_move_track(T);
                    } else if (et == "RecolorTrack") {
                        ho::events::store_recolor_track(T);
                    } else if (et == "SetFilter") {
                        ho::events::store_set_filter(T);
                    } else if (et == "SetFilterAdvanced") {
                        // 6.648：原来是 `SetFilter || SetFilterAdvanced` 一支 + 末尾永不可达的重复分支；
                        //   改成两条各自可达的支，SetFilterAdvanced.cpp 的转发函数不再吃灰（行为不变：
                        //   store_set_filter_advanced 只是转调 store_set_filter，advanced 由 store 里按 et 置位）。
                        ho::events::store_set_filter_advanced(T);
                    } else if (et == "ScreenTile") {
                        ho::events::store_screen_tile(T);
                    } else if (et == "HallOfMirrors") {
                        ho::events::store_hall_of_mirrors(T);
                    } else if (et == "MoveDecorations") {
                        ho::events::store_move_decorations(T);
                    } else if (et == "RepeatEvents") {
                        ho::events::store_repeat_events(T);
                    } else if (et == "AnimateTrack") {
                        ho::events::store_animate_track(T);
                    } else if (et == "ChangeTrack") {
                        ho::events::store_change_track(T);
                    } else if (et == "ScreenScroll") {
                        ho::events::store_screen_scroll(T);
                    } else if (et == "SetPlanetRotation") {
                        ho::events::store_set_planet_rotation(T);
                    } else if (et == "ScaleMargin") {
                        ho::events::store_scale_margin(T);
                    } else if (et == "SetConditionalEvents") {
                        ho::events::store_set_conditional_events(T);
                    } else if (et == "SetInputEvent") {
                        ho::events::store_set_input_event(T);
                    } else if (et == "SetHitsound") {
                        ho::events::store_set_hitsound(T);
                    } else if (et == "SetHoldSound") {
                        // 原版枚举名就是 SetHoldSound（ADOFAI/LevelEventType.cs:39），这里不再额外兼容
                        //   "SetHoldsound" 那种手写拼法 —— 读谱时的 canon_event_type 已把大小写归一化。
                        ho::events::store_set_hold_sound(T);
                    } else if (et == "PlaySound") {
                        ho::events::store_play_sound(T);
                    } else if (et == "SetFloorIcon") {
                        ho::events::store_set_floor_icon(T);
                    } else if (et == "Checkpoint") {
                        ho::events::store_checkpoint(T);
                    } else if (et == "Multitap") {
                        ho::events::store_multitap(T);
                    } else if (et == "TileDimensions") {
                        ho::events::store_tile_dimensions(T);
                    } else if (et == "SetDefaultText") {
                        ho::events::store_set_default_text(T);
                    } else if (et == "SetText") {
                        ho::events::store_set_text(T);
                    } else if (et == "SetObject") {
                        ho::events::store_set_object(T);
                    } else if (et == "FreeRoam") {
                        ho::events::store_freeroam(T);
                    } else if (et == "FreeRoamTwirl") {
                        ho::events::store_freeroam_twirl(T);
                    } else if (et == "FreeRoamRemove") {
                        ho::events::store_freeroam_remove(T);
                    } else if (et == "Bookmark") {
                        ho::events::store_bookmark(T);
                    } else if (et == "EditorComment") {
                        ho::events::store_editor_comment(T);
                    } else if (et == "AutoPlayTiles") {
                        ho::events::store_autoplay_tiles(T);
                    } else if (et == "CallMethod" || et == "AddComponent") {
                        // 6.648：原版这两个是 Unity 反射入口（ffxCallMethod.cs / ffxAddComponent.cs：
                        //   MethodInfo.Invoke / AddComponent(type)），本引擎没有可对应的宿主对象。
                        //   以前是在属性读取器里把 method/component/properties 吞掉、静默丢弃；
                        //   现在显式报一行，谱面里真出现时能被看见，而不是"悄悄没效果"。
                        std::fprintf(stderr, "[Events] %s at floor %d: Unity reflection, unsupported -> ignored\n",
                                     et.c_str(), floor);
                    }
                }
            }
        } else if (key == "decorations") {
            if (sc.next() == '[') {
                while (true) {
                    sc.skip_ws();
                    int ch = sc.peek();
                    if (ch < 0 || ch == ']') { sc.next(); break; }
                    if (ch != '{') { sc.next(); continue; }
                    sc.next();

                    Decoration d{};
                    std::string et, img_fn;
                    // SRC: scrVisualDecoration.cs:434-435
                    //   spriteRenderer.enabled = !isMask() && visible;
                    //   spriteMask.enabled     =  isMask() && visible;
                    // maskingType == "Mask" 的装饰**本身不画**，它只作为 SpriteMask 去裁剪
                    // 其它 VisibleInside/OutsideMask 的装饰。把它当普通 sprite 画出来就是
                    // 「158s 起屏幕中央出现巨型彩虹色轮」这类事故（4_31 rainbow.png 正是 Mask）。
                    bool is_mask_deco = false;
                    // 粒子：sizeOverLifetime（百分比，[起始,结束]）与 color 渐变里的平均 alpha
                    double sol0 = 100.0, sol1 = 100.0;
                    float par_alpha = -1.0f;
                    // AddParticle 的数值字段可能是 [min,max] 也可能是单个数字：取第一个数
                    auto scalar_or_first = [&]() -> double {
                        if (sc.peek() == '[') {
                            sc.next();
                            sc.skip_ws();
                            double a = 0.0;
                            if (sc.peek() == '[') {
                                sc.next();
                                sc.skip_ws();
                                a = sc.read_number();
                            } else if (sc.peek() >= 0 && sc.peek() != ']') {
                                a = sc.read_number();
                            }
                            int guard = 0;
                            while (sc.peek() >= 0 && guard < 4096) { if (sc.next() == ']') break; ++guard; }
                            return a;
                        }
                        return sc.read_number();
                    };
                    // 同一字段可能是 [min,max]（随机区间）：取两数平均值，贴近原版 Unity MinMaxCurve 的期望
                    auto scalar_avg = [&]() -> double {
                        if (sc.peek() == '[') {
                            sc.next();
                            sc.skip_ws();
                            double a = 0.0, b = 0.0;
                            if (sc.peek() == '[') {
                                sc.next(); sc.skip_ws(); a = sc.read_number(); sc.skip_ws();
                                while (sc.peek() >= 0 && sc.peek() != ']' && sc.peek() != ',') sc.next();
                                if (sc.peek() == ',') sc.next();
                                sc.skip_ws(); b = sc.read_number();
                            } else if (sc.peek() >= 0 && sc.peek() != ']') {
                                a = sc.read_number(); b = a;
                            }
                            int guard = 0;
                            while (sc.peek() >= 0 && guard < 4096) { if (sc.next() == ']') break; ++guard; }
                            return 0.5 * (a + b);
                        }
                        return sc.read_number();
                    };
                    // 同 scalar_avg，但同时把两端点交出来（Unity 的 MinMaxCurve 随机区间）
                    auto scalar_pair = [&](double& lo, double& hi) {
                        lo = 0.0; hi = 0.0;
                        if (sc.peek() == '[') {
                            sc.next();
                            sc.skip_ws();
                            if (sc.peek() == '[') {
                                sc.next(); sc.skip_ws(); lo = sc.read_number(); sc.skip_ws();
                                while (sc.peek() >= 0 && sc.peek() != ']' && sc.peek() != ',') sc.next();
                                if (sc.peek() == ',') { sc.next(); sc.skip_ws(); hi = sc.read_number(); }
                            } else if (sc.peek() >= 0 && sc.peek() != ']') {
                                lo = sc.read_number(); hi = lo;
                            }
                            int g = 0;
                            while (sc.peek() >= 0 && g < 4096) { if (sc.next() == ']') break; ++g; }
                            return;
                        }
                        lo = hi = sc.read_number();
                    };
                    // [[x0,y0],[x1,y1]] → x0,y0,x1,y1（SRC: scrParticleDecoration.cs:176-178 的 Vector2Range）
                    auto dec_read_vrange = [&](double& ax, double& ay, double& bx, double& by) -> bool {
                        sc.skip_ws_only();
                        if (sc.peek() != '[') { sc.skip_value(); return false; }
                        sc.next(); sc.skip_ws();
                        auto pair = [&](double& a, double& b) -> bool {
                            if (sc.peek() != '[') return false;
                            sc.next(); sc.skip_ws();
                            bool got = false;
                            if (sc.peek() >= 0 && sc.peek() != ']') { a = sc.read_number(); got = true; }
                            sc.skip_ws();
                            while (sc.peek() >= 0 && sc.peek() != ']' && sc.peek() != ',') sc.next();
                            if (sc.peek() == ',') { sc.next(); sc.skip_ws(); if (sc.peek() >= 0 && sc.peek() != ']') { b = sc.read_number(); got = true; } }
                            int g = 0;
                            while (sc.peek() >= 0 && g < 4096) { if (sc.next() == ']') break; ++g; }
                            return got;
                        };
                        bool g1 = pair(ax, ay);
                        sc.skip_ws();
                        while (sc.peek() >= 0 && sc.peek() != '[' && sc.peek() != ']') sc.next();
                        bool g2 = (sc.peek() == '[') ? pair(bx, by) : false;
                        int g = 0;
                        while (sc.peek() >= 0 && g < 4096) { if (sc.next() == ']') break; ++g; }
                        return g1 && g2;
                    };
                    // colorOverLifetime 的 alphaKeys 与 colorKeys（SRC: scrParticleDecoration.cs:187-189）：各存最多 8 个停靠点并按时间排序
                    auto dec_read_col_over_keys = [&](std::vector<ParticleAlphaKey>& adst, std::vector<ParticleColorKey>& cdst) {
                        sc.skip_ws_only();
                        if (sc.peek() != '{') { sc.skip_value(); return; }
                        sc.next();
                        while (true) {
                            sc.skip_ws();
                            int c = sc.peek();
                            if (c < 0) break;
                            if (c == '}') { sc.next(); break; }
                            if (c == ',') { sc.next(); continue; }
                            std::string k2;
                            if (!sc.read_string(k2)) break;
                            sc.skip_ws();
                            if (sc.peek() == ':') sc.next();
                            sc.skip_ws();
                            if (k2 == "alphaKeys" && sc.peek() == '[') {
                                sc.next();
                                while (true) {
                                    sc.skip_ws();
                                    int c2 = sc.peek();
                                    if (c2 < 0) break;
                                    if (c2 == ']') { sc.next(); break; }
                                    if (c2 == ',') { sc.next(); continue; }
                                    if (c2 != '{') { sc.skip_value(); continue; }
                                    sc.next();
                                    double kt = 0.0, ka = 1.0;
                                    while (true) {
                                        sc.skip_ws();
                                        int c3 = sc.peek();
                                        if (c3 < 0) break;
                                        if (c3 == '}') { sc.next(); break; }
                                        if (c3 == ',') { sc.next(); continue; }
                                        std::string k3;
                                        if (!sc.read_string(k3)) break;
                                        sc.skip_ws();
                                        if (sc.peek() == ':') sc.next();
                                        sc.skip_ws();
                                        if (k3 == "time") kt = sc.read_number();
                                        else if (k3 == "alpha") ka = sc.read_number();
                                        else sc.skip_value();
                                    }
                                    if (adst.size() < 8) adst.push_back({static_cast<float>(kt), static_cast<float>(ka)});
                                }
                            } else if (k2 == "colorKeys" && sc.peek() == '[') {
                                sc.next();
                                while (true) {
                                    sc.skip_ws();
                                    int c2 = sc.peek();
                                    if (c2 < 0) break;
                                    if (c2 == ']') { sc.next(); break; }
                                    if (c2 == ',') { sc.next(); continue; }
                                    if (c2 != '{') { sc.skip_value(); continue; }
                                    sc.next();
                                    double kt = 0.0; std::string kc;
                                    while (true) {
                                        sc.skip_ws();
                                        int c3 = sc.peek();
                                        if (c3 < 0) break;
                                        if (c3 == '}') { sc.next(); break; }
                                        if (c3 == ',') { sc.next(); continue; }
                                        std::string k3;
                                        if (!sc.read_string(k3)) break;
                                        sc.skip_ws();
                                        if (sc.peek() == ':') sc.next();
                                        sc.skip_ws();
                                        if (k3 == "time") kt = sc.read_number();
                                        else if (k3 == "color") { if (sc.peek() == '"') sc.read_string(kc); else sc.skip_value(); }
                                        else sc.skip_value();
                                    }
                                    if (cdst.size() < 8 && !kc.empty()) {
                                        uint32_t c8 = parse_hex_color(kc.data(), kc.size(), 0xFFFFFFFFu);
                                        cdst.push_back({static_cast<float>(kt),
                                                        static_cast<float>(c8 & 0xFF) / 255.0f,
                                                        static_cast<float>((c8 >> 8) & 0xFF) / 255.0f,
                                                        static_cast<float>((c8 >> 16) & 0xFF) / 255.0f});
                                    }
                                }
                            } else sc.skip_value();
                        }
                        if (adst.size() > 1) std::stable_sort(adst.begin(), adst.end(), [](const ParticleAlphaKey& a, const ParticleAlphaKey& b) { return a.t < b.t; });
                        if (cdst.size() > 1) std::stable_sort(cdst.begin(), cdst.end(), [](const ParticleColorKey& a, const ParticleColorKey& b) { return a.t < b.t; });
                    };
                    ho::events::DecoTemps D{
                    out, img_map, d, img_fn, is_mask_deco, sol0,
                    sol1, par_alpha
                    };
                    while (true) {
                        sc.skip_ws();
                        int kch = sc.peek();
                        if (kch < 0 || kch == '}') { sc.next(); break; }
                        if (kch != '"') { sc.next(); continue; }
                        sc.read_string(key);
                        sc.skip_ws_only();
                        if (sc.peek() == ':') sc.next();
                        sc.skip_ws_only();

                        if (key == "floor") d.floor = static_cast<int32_t>(sc.read_int());
                        else if (key == "eventType") { sc.read_string(et); et = ho::parse::canon_event_type(et); }
                        else if (key == "decorationImage") { if (sc.peek() == '"') sc.read_string(img_fn); else sc.skip_value(); }
                        else if (key == "tag") { if (sc.peek() == '"') sc.read_string(d.tag); else sc.skip_value(); }
                        else if (key == "visible") d.visible = sc.read_bool() ? 1 : 0;
                        else if (key == "maskingType") {
                            if (sc.peek() == '"') {
                                sc.read_string(val_str);
                                if (val_str == "Mask") d.masking_type = 1;
                                else if (val_str == "VisibleInsideMask") d.masking_type = 2;
                                else if (val_str == "VisibleOutsideMask") d.masking_type = 3;
                                else d.masking_type = 0;
                            } else sc.skip_value();
                        }
                        else if (key == "useMaskingDepth") d.use_mask_depth = sc.read_bool() ? 1 : 0;
                        else if (key == "maskingFrontDepth") d.mask_front_depth = static_cast<int32_t>(sc.read_int());
                        else if (key == "maskingBackDepth") d.mask_back_depth = static_cast<int32_t>(sc.read_int());
                        else if (key == "maskingTarget") { if (sc.peek() == '"') sc.read_string(d.mask_target_tag); else sc.skip_value(); }
                        else if (key == "autoPlay") d.p_auto = sc.read_bool() ? 1 : 0;
                        else if (key == "relativeTo") {
                            if (sc.peek() == '"') {
                                sc.read_string(val_str);
                                if (val_str == "Camera") d.rel_to = 1;
                                else if (val_str == "Global") d.rel_to = 2;
                                else if (val_str == "RedPlanet") d.rel_to = 3;
                                else if (val_str == "BluePlanet") d.rel_to = 4;
                                else if (val_str == "CameraAspect") d.rel_to = 5;
                                else d.rel_to = 0;
                            } else sc.skip_value();
                        }
                        else if (key == "imageSmoothing") d.image_smoothing = sc.read_bool() ? 1 : 0;
                        else if (key == "blendMode") {
                            if (sc.peek() == '"') {
                                sc.read_string(val_str);
                                if (val_str == "LinearDodge" || val_str == "Additive") d.blend_mode = 1;
                                else if (val_str == "Screen") d.blend_mode = 2;
                                else if (val_str == "Multiply") d.blend_mode = 3;
                                else if (val_str == "Difference") d.blend_mode = 4;
                                else if (val_str == "Overlay") d.blend_mode = 5;
                                else if (val_str == "SoftLight") d.blend_mode = 6;
                                else d.blend_mode = 0;
                            } else sc.skip_value();
                        }
                        else if (key == "lockRotation") d.lock_rot = sc.read_bool() ? 1 : 0;
                        else if (key == "lockScale") d.lock_scale = sc.read_bool() ? 1 : 0;
                        else if (key == "stickToFloor") d.stick_to_floor = sc.read_bool() ? 1 : 0;
                        else if (key == "position") { double x=0,y=0; uint8_t hx=0,hy=0; sc.read_nullable_vec2(x,y,hx,hy); if(hx) d.pos_x=static_cast<float>(x); if(hy) d.pos_y=static_cast<float>(y); }
                        else if (key == "pivotOffset") { double x=0,y=0; uint8_t hx=0,hy=0; sc.read_nullable_vec2(x,y,hx,hy); if(hx) d.pivot_x=static_cast<float>(x); if(hy) d.pivot_y=static_cast<float>(y); }
                        else if (key == "cropPivotOffset") { double x=0,y=0; uint8_t hx=0,hy=0; sc.read_nullable_vec2(x,y,hx,hy); if(hx) d.crop_pivot_x=static_cast<float>(x/100.0); if(hy) d.crop_pivot_y=static_cast<float>(y/100.0); }
                        else if (key == "originalSize") { double x=0,y=0; uint8_t hx=0,hy=0; sc.read_nullable_vec2(x,y,hx,hy); if(hx) d.orig_w=static_cast<float>(x); if(hy) d.orig_h=static_cast<float>(y); }
                        else if (key == "scale") { double x=100,y=100; uint8_t hx=0,hy=0; sc.read_nullable_vec2(x,y,hx,hy); if(hx) d.scale_x=static_cast<float>(x); if(hy) d.scale_y=static_cast<float>(y); }
                        else if (key == "tile") { double x=1,y=1; uint8_t hx=0,hy=0; sc.read_nullable_vec2(x,y,hx,hy); if(hx) d.tile_x=static_cast<float>(x); if(hy) d.tile_y=static_cast<float>(y); }
                        else if (key == "parallax") { double x=0,y=0; uint8_t hx=0,hy=0; sc.read_nullable_vec2(x,y,hx,hy); if(hx) d.parallax_x=static_cast<float>(x); if(hy) d.parallax_y=static_cast<float>(y); }
                        else if (key == "parallaxOffset") { double x=0,y=0; uint8_t hx=0,hy=0; sc.read_nullable_vec2(x,y,hx,hy); if(hx) d.parallax_ox=static_cast<float>(x); if(hy) d.parallax_oy=static_cast<float>(y); }
                        else if (key == "rotation") d.rot_deg = static_cast<float>(sc.read_number());
                        else if (key == "opacity") d.opacity = static_cast<float>(sc.read_number());
                        // ---- 2.9：文字 / 粒子 装饰 ----
                        else if (key == "decText") { sc.read_string(d.text); }
                        // 字号不在事件里（scrTextDecoration.cs:50-56 startingSize 取自 prefab、:64-77 ×fontData.fontScale）
                        // 谱面若写 fontSize 一律忽略，只留诊断日志，避免再被假键误导
                        else if (key == "fontSize") {
                            const double bogus = sc.read_number();
                            if (EngineConfig::get().decodbg) std::fprintf(stderr, "[Deco] ignore fontSize=%.2f (not in src; prefab startingSize 40)\n", bogus);
                        }
                        else if (key == "font") {
                            sc.read_string(val_str);
                            d.font_id = static_cast<uint8_t>(
                                val_str == "Arial" ? 1 :
                                val_str == "ComicSansMS" ? 2 :
                                val_str == "CourierNew" ? 3 :
                                val_str == "Georgia" ? 4 :
                                val_str == "Impact" ? 5 :
                                val_str == "TimesNewRoman" ? 6 : 0);
                        }
                        else if (key == "alignment") {
                            sc.read_string(val_str);
                            d.text_align = static_cast<uint8_t>(val_str == "Center" ? 1 : val_str == "Right" ? 2 : 0);
                        }
                        // ---- AddObject 对象参数：逐键对应 scrDecoration.cs:619-645 ----
                        else if (key == "objectType") {
                            sc.read_string(val_str);
                            d.obj.type = static_cast<uint8_t>(
                                val_str == "Floor" ? 0 : val_str == "Planet" ? 1 : val_str == "PlayerBubble" ? 2 : 3);
                        }
                        else if (key == "planetColorType") { sc.read_string(val_str);
                            d.obj.planet_color_type = static_cast<uint8_t>(
                                val_str == "DefaultRed" ? 0 : val_str == "DefaultBlue" ? 1 : val_str == "Gold" ? 2 :
                                val_str == "Overseer" ? 3 : val_str == "Custom" ? 4 : 0); }
                        else if (key == "planetColor") { sc.read_string(val_str);
                            d.obj.planet_color = parse_hex_color(val_str.data(), val_str.size(), d.obj.planet_color); }
                        else if (key == "planetTailColor") { sc.read_string(val_str);
                            d.obj.planet_tail_color = parse_hex_color(val_str.data(), val_str.size(), d.obj.planet_tail_color); }
                        else if (key == "trackType") { sc.read_string(val_str);
                            d.obj.track_type = static_cast<uint8_t>(val_str == "Midspin" ? 1 : 0); }
                        else if (key == "trackAngle") d.obj.track_angle = static_cast<float>(sc.read_number());
                        else if (key == "trackColor") { sc.read_string(val_str);
                            d.obj.track_color = parse_hex_color(val_str.data(), val_str.size(), d.obj.track_color); }
                        else if (key == "secondaryTrackColor") { sc.read_string(val_str);
                            d.obj.track2_color = parse_hex_color(val_str.data(), val_str.size(), d.obj.track2_color); }
                        else if (key == "trackColorType") { sc.read_string(val_str);
                            d.obj.track_color_type = static_cast<uint8_t>(
                                val_str == "Single" ? 0 : val_str == "Glow" ? 1 : val_str == "Blink" ? 2 :
                                val_str == "Switch" ? 3 : val_str == "Rainbow" ? 4 : val_str == "Volume" ? 5 : 0); }
                        else if (key == "trackColorAnimDuration") d.obj.track_color_anim = static_cast<float>(sc.read_number());
                        else if (key == "trackOpacity") d.obj.track_opacity = static_cast<float>(sc.read_number());
                        else if (key == "trackStyle") { sc.read_string(val_str);
                            d.obj.track_style = static_cast<uint8_t>(
                                val_str == "Standard" ? 0 : val_str == "Neon" ? 1 : val_str == "NeonLight" ? 2 :
                                val_str == "Basic" ? 3 : val_str == "Gems" ? 4 : val_str == "Minimal" ? 5 : 0); }
                        else if (key == "trackGlowEnabled") d.obj.track_glow_en = static_cast<uint8_t>(sc.read_bool());
                        else if (key == "trackGlowColor") { sc.read_string(val_str);
                            d.obj.track_glow_color = parse_hex_color(val_str.data(), val_str.size(), d.obj.track_glow_color); }
                        else if (key == "trackIcon") { sc.read_string(val_str); d.obj.track_icon = parse_floor_icon(val_str); }
                        else if (key == "trackIconAngle") d.obj.track_icon_angle = static_cast<float>(sc.read_number());
                        else if (key == "trackIconFlipped") d.obj.track_icon_flipped = static_cast<uint8_t>(sc.read_bool());
                        else if (key == "trackRedSwirl") d.obj.track_red_swirl = static_cast<uint8_t>(sc.read_bool());
                        else if (key == "trackGraySetSpeedIcon") d.obj.track_gray_set_speed = static_cast<uint8_t>(sc.read_bool());
                        else if (key == "trackSetSpeedIconBpm") d.obj.track_ss_bpm = static_cast<float>(sc.read_number());
                        else if (key == "trackIconOutlines") d.obj.track_icon_outline = static_cast<uint8_t>(sc.read_bool());
                        else if (key == "bubbleAppearStartOffset") d.obj.bubble_appear_start = static_cast<int16_t>(sc.read_number());
                        else if (key == "bubbleAppearEndOffset") d.obj.bubble_appear_end = static_cast<int16_t>(sc.read_number());
                        else if (key == "bubbleDisappearOffset") d.obj.bubble_disappear = static_cast<int16_t>(sc.read_number());
                        else if (key == "bubbleSpawnOffset") d.obj.bubble_spawn = static_cast<int16_t>(sc.read_number());
                        else if (key == "syncFloorDepth") d.obj.sync_floor_depth = static_cast<uint8_t>(sc.read_bool());
                        else if (key == "emissionRate") d.p_rate = static_cast<float>(scalar_avg());
                        else if (key == "particleLifetime") {
                            double lo = 1.0, hi = 1.0;
                            scalar_pair(lo, hi);
                            d.p_life_lo = static_cast<float>(lo); d.p_life_hi = static_cast<float>(hi);
                            d.p_life = static_cast<float>(0.5 * (lo + hi));
                        }
                        else if (key == "particleSize") {
                            double lo = 10.0, hi = 10.0;
                            scalar_pair(lo, hi);
                            d.p_size_lo = static_cast<float>(lo); d.p_size_hi = static_cast<float>(hi);
                            d.p_size = static_cast<float>(0.5 * (lo + hi));
                        }
                        // SRC: scrParticleDecoration.cs:176-178 —— velocity 是 Vector2Range：
                        //   [[x0,y0],[x1,y1]] ⇒ x∈[x0,x1]、y∈[y0,y1]，单位 tileSize。
                        else if (key == "velocity") {
                            double ax = 0.0, ay = 0.0, bx = 0.0, by = 0.0;
                            if (dec_read_vrange(ax, ay, bx, by)) {
                                d.p_vx = static_cast<float>(0.5 * (ax + bx));
                                d.p_vx2 = static_cast<float>(0.5 * std::fabs(bx - ax));
                                d.p_vy = static_cast<float>(0.5 * (ay + by));
                                d.p_vy2 = static_cast<float>(0.5 * std::fabs(by - ay));
                            }
                        }
                        else if (key == "shapeRadius") d.p_spread = static_cast<float>(scalar_or_first());
                        else if (key == "gravity") d.p_gravity = static_cast<float>(scalar_or_first());
                        // ---- HORB0078：粒子系统的其余参数（SRC: scrParticleDecoration.cs:141-211）----
                        else if (key == "maxParticles") d.p_max = static_cast<float>(sc.read_int());
                        else if (key == "randomSeed") d.p_seed = static_cast<uint32_t>(std::max<int64_t>(0, sc.read_int()));
                        else if (key == "simulationSpeed") d.p_sim = static_cast<float>(sc.read_number() / 100.0);
                        else if (key == "arc") d.p_arc = static_cast<float>(sc.read_number());
                        else if (key == "playDuration") d.p_play_dur = static_cast<float>(sc.read_number());
                        else if (key == "loop") d.p_loop = sc.read_bool() ? 1 : 0;
                        else if (key == "shapeType") {
                            if (sc.peek() == '"') { sc.read_string(val_str); d.p_shape = (val_str == "Rectangle") ? 1 : 0; }
                            else sc.skip_value();
                        }
                        else if (key == "arcMode") {
                            if (sc.peek() == '"') {
                                sc.read_string(val_str);
                                d.p_arc_mode = (val_str == "BurstSpread") ? 1 : (val_str == "Loop") ? 2 : (val_str == "PingPong") ? 3 : 0;
                            } else sc.skip_value();
                        }
                        else if (key == "startRotation") {
                            double lo = 0.0, hi = 0.0;
                            scalar_pair(lo, hi);
                            d.p_srot_lo = static_cast<float>(lo * (PI / 180.0));
                            d.p_srot_hi = static_cast<float>(hi * (PI / 180.0));
                        }
                        else if (key == "rotationOverTime") {
                            double lo = 0.0, hi = 0.0;
                            scalar_pair(lo, hi);
                            d.p_rotot_lo = static_cast<float>(lo);
                            d.p_rotot_hi = static_cast<float>(hi);
                        }
                        else if (key == "velocityLimitOverLifetime") {
                            double lo = 0.0, hi = 0.0;
                            scalar_pair(lo, hi);
                            d.p_drag0 = static_cast<float>(lo / 100.0);
                            d.p_drag1 = static_cast<float>(hi / 100.0);
                        }
                        else if (key == "simulationSpace") {
                            if (sc.peek() == '"') { sc.read_string(val_str); d.p_sim_space = (val_str == "World") ? 1 : 0; }
                            else sc.skip_value();
                        }
                        else if (key == "randomTextureTiling") {
                            double x = 1.0, y = 1.0; uint8_t hx = 0, hy = 0;
                            sc.read_nullable_vec2(x, y, hx, hy);
                            d.p_tile_x = static_cast<int16_t>(std::max(1, static_cast<int>(std::lround(x))));
                            d.p_tile_y = static_cast<int16_t>(std::max(1, static_cast<int>(std::lround(y))));
                        }
                        else if (key == "sizeOverLifetime") {
                            double a = 100.0, b = 100.0;
                            if (sc.peek() == '[') {
                                sc.next(); sc.skip_ws();
                                if (sc.peek() >= 0 && sc.peek() != ']') a = sc.read_number();
                                sc.skip_ws();
                                while (sc.peek() >= 0 && sc.peek() != ']' && sc.peek() != ',') sc.next();
                                if (sc.peek() == ',') { sc.next(); sc.skip_ws(); b = sc.read_number(); }
                                int guard = 0;
                                while (sc.peek() >= 0 && guard < 4096) { if (sc.next() == ']') break; ++guard; }
                            } else sc.skip_value();
                            sol0 = a; sol1 = b;
                        }
                        else if (key == "colorOverLifetime") dec_read_col_over_keys(d.p_alpha, d.p_col_over);
                        else if (key == "depth") d.depth = static_cast<int32_t>(sc.read_int());
                        else if (key == "color") {
                            if (sc.peek() == '"') {
                                sc.read_string(val_str);
                                d.color = parse_hex_color(val_str.data(), val_str.size(), d.color);
                            } else if (sc.peek() == '{') {
                                // 原版 color 是 Unity MinMaxGradient：{"mode","color1","gradient1":{"alphaKeys":[...],"colorKeys":[...]}}
                                // 按 time 梯形积分求平均 alpha 与颜色（对齐 Unity Gradient）
                                auto read_key_arrays = [&]() {
                                    std::vector<GradAlphaKey> akeys;
                                    std::vector<GradColorKey> ckeys;
                                    while (true) {
                                        sc.skip_ws();
                                        int ch = sc.peek();
                                        if (ch < 0) break;
                                        if (ch == '}') { sc.next(); break; }
                                        if (ch == ',') { sc.next(); continue; }
                                        std::string k2;
                                        if (!sc.read_string(k2)) break;
                                        sc.skip_ws();
                                        if (sc.peek() == ':') sc.next();
                                        sc.skip_ws();
                                        if ((k2 == "alphaKeys" || k2 == "colorKeys") && sc.peek() == '[') {
                                            sc.next();
                                            while (true) {
                                                sc.skip_ws();
                                                int c2 = sc.peek();
                                                if (c2 < 0) break;
                                                if (c2 == ']') { sc.next(); break; }
                                                if (c2 == ',') { sc.next(); continue; }
                                                if (c2 != '{') { sc.skip_value(); continue; }
                                                sc.next();
                                                double kt = 0.0;
                                                double av = -1.0; std::string cv;
                                                while (true) {
                                                    sc.skip_ws();
                                                    int c3 = sc.peek();
                                                    if (c3 < 0) break;
                                                    if (c3 == '}') { sc.next(); break; }
                                                    if (c3 == ',') { sc.next(); continue; }
                                                    std::string k3;
                                                    if (!sc.read_string(k3)) break;
                                                    sc.skip_ws();
                                                    if (sc.peek() == ':') sc.next();
                                                    sc.skip_ws();
                                                    if (k3 == "time") kt = sc.read_number();
                                                    else if (k3 == "alpha") av = sc.read_number();
                                                    else if (k3 == "color") { if (sc.peek() == '"') sc.read_string(cv); else sc.skip_value(); }
                                                    else sc.skip_value();
                                                }
                                                if (av >= 0.0) akeys.push_back({kt, av});
                                                if (!cv.empty()) {
                                                    uint32_t c8 = parse_hex_color(cv.data(), cv.size(), 0xFFFFFFFFu);
                                                    ckeys.push_back({kt, static_cast<double>(c8 & 0xFF), static_cast<double>((c8 >> 8) & 0xFF), static_cast<double>((c8 >> 16) & 0xFF)});
                                                }
                                            }
                                        } else if (k2 == "color1" && sc.peek() == '"') {
                                            std::string v; sc.read_string(v);
                                            d.color = parse_hex_color(v.data(), v.size(), d.color);
                                        } else sc.skip_value();
                                    }
                                    integrate_color_keys(ckeys, d.color);
                                    if (!akeys.empty()) par_alpha = static_cast<float>(integrate_alpha_keys(akeys));
                                };
                                sc.next(); // '{'
                                while (true) {
                                    sc.skip_ws();
                                    int ch = sc.peek();
                                    if (ch < 0) break;
                                    if (ch == '}') { sc.next(); break; }
                                    if (ch == ',') { sc.next(); continue; }
                                    std::string k2;
                                    if (!sc.read_string(k2)) break;
                                    sc.skip_ws();
                                    if (sc.peek() == ':') sc.next();
                                    sc.skip_ws();
                                    if (k2 == "color1" && sc.peek() == '"') {
                                        std::string v; sc.read_string(v);
                                        d.color = parse_hex_color(v.data(), v.size(), d.color);
                                    } else if (k2 == "gradient1" && sc.peek() == '{') {
                                        sc.next(); read_key_arrays();
                                    } else if ((k2 == "alphaKeys" || k2 == "colorKeys") && sc.peek() == '[') {
                                        // 顶层直接给 keys 的旧格式：退回一层重新解析
                                        read_key_arrays();
                                    } else sc.skip_value();
                                }
                            } else {
                                sc.skip_value();
                            }
                        }
                        else sc.skip_value();
                    }
                    if (et.empty() || et == "AddDecoration") {
                        ho::events::store_add_decoration(D);
                    } else if (et == "AddText") {
                        ho::events::store_add_text(D);
                    } else if (et == "AddParticle") {
                        ho::events::store_add_particle(D);
                    } else if (et == "AddObject") {
                        ho::events::store_add_object(D);
                    }
                }
            }
        } else {
            sc.skip_value();
        }
    }

    std::fclose(fp);

    if (raw_angles.empty()) return false;
    // 6.305：不再在末尾补"终点砖"。原版 scrLevelMaker.InstantiateFloatFloors L488-547 建的是
    //   floor0（起始砖/pad，entryTime=0，倒计时期间站的那块）+ 每个 angleData 一块，共 N+1 块；
    //   最后一块（floors[N]）就是谱面最后一块角度砖、踩上去就过关 —— 原版**没有终点砖**。
    //   实测（Mod dumptimes，beat10s 10 个角度砖）：floors=11，entryTime = 0,4,5,6,…,13，
    //   即 floor1 正好落在音乐起点（countdown=4），floor10=13 结束。
    //   我方旧实现补的那块在**末尾**且要多走一拍（14.0），等于谱面结束后还多一块砖/一拍。
    const size_t N = raw_angles.size();

    // Compact Twirl parity (floor 0..N)
    std::vector<uint8_t> twirl_parity(N + 1, 0);
    for (int32_t fl : twirl_floors) {
        if (fl >= 0 && static_cast<size_t>(fl) <= N) twirl_parity[fl] ^= 1;
    }
    twirl_floors.clear();
    twirl_floors.shrink_to_fit();

    auto cmp_floor = [](const auto& a, const auto& b) { return a.floor < b.floor; };
    if (!std::is_sorted(setspeeds.begin(), setspeeds.end(), cmp_floor)) std::stable_sort(setspeeds.begin(), setspeeds.end(), cmp_floor);
    if (!std::is_sorted(multiplanets.begin(), multiplanets.end(), cmp_floor)) std::stable_sort(multiplanets.begin(), multiplanets.end(), cmp_floor);
    if (!std::is_sorted(pauses.begin(), pauses.end(), cmp_floor)) std::stable_sort(pauses.begin(), pauses.end(), cmp_floor);
    if (!std::is_sorted(freeroams.begin(), freeroams.end(), cmp_floor)) std::stable_sort(freeroams.begin(), freeroams.end(), cmp_floor);
    if (!std::is_sorted(postracks.begin(), postracks.end(), cmp_floor)) std::stable_sort(postracks.begin(), postracks.end(), cmp_floor);
    if (!std::is_sorted(colortracks.begin(), colortracks.end(), cmp_floor)) std::stable_sort(colortracks.begin(), colortracks.end(), cmp_floor);
    if (!std::is_sorted(raw_colors.begin(), raw_colors.end(), cmp_floor)) std::stable_sort(raw_colors.begin(), raw_colors.end(), cmp_floor);
    if (!std::is_sorted(hides.begin(), hides.end(), cmp_floor)) std::stable_sort(hides.begin(), hides.end(), cmp_floor);
    if (!std::is_sorted(raw_cams.begin(), raw_cams.end(), cmp_floor)) std::stable_sort(raw_cams.begin(), raw_cams.end(), cmp_floor);

    const double pitch_mul = ho::time::pitch_mul(out.settings.song_pitch);   // 6.640：唯一下限
    // 6.561：倒计时长度归时间系统（systems\time\time.cpp），算式与原来逐位一致
    out.countdown_ns = ho::time::countdown_ns(static_cast<double>(out.settings.bpm), pitch_mul,
                                              static_cast<double>(out.settings.countdown_ticks));

    // 严格按 scrLevelMaker.cs:505-557 & 625-650 建 N+1 块地板（floor[0]..floor[N]）：
    //   - floor[0] 在原点、t=0、entry_deg=180
    //   - 对每个 i=0..N-1：angleData[i]==999 时 floor[i].is_midspin=1 且 exit_deg=entry_deg（反向）
    //   - floor[i+1] 沿 floor[i].exit_deg 前进 1 格；i==N 为终点门，exit_deg=entry_deg+180
    out.tiles.resize(N + 1);
    double bpm = out.settings.bpm;
    int sign = 1;
    uint8_t planets = 2;
    double cur_x = 0.0, cur_y = 0.0;
    double cur_scale = 1.0, cur_opacity = 1.0, cur_rot = 0.0;
    uint32_t cur_color = out.settings.track_color;
    TrackStyle cur_style = out.settings.track_style;
    uint8_t cur_icon_outline = out.settings.floor_icon_outlines;
    uint32_t cc_c1 = out.settings.track_color;
    uint32_t cc_c2 = out.settings.sec_track_color;
    uint8_t cc_type = out.settings.track_color_type;
    uint8_t cc_pulse = out.settings.track_pulse_type;
    float cc_dur = static_cast<float>(out.settings.track_anim_dur);
    float cc_plen = static_cast<float>(out.settings.track_pulse_len);
    TrackStyle cc_style = out.settings.track_style;
    int32_t cc_tex = out.settings.track_tex_index;
    float cc_tscale = out.settings.track_tex_scale;
    float cc_glow = static_cast<float>(out.settings.track_glow_intensity);
    uint32_t cur_seg = 0;
    uint8_t cur_hide_icon = 0;
    int64_t cur_t_ns = 0;
    uint8_t plist[3] = {0, 1, 2};
    int plen = 2;
    int pidx = 0;

    double prev_exit_deg = 0.0;
    double prev_start_deg = 180.0;
    bool prev_is_mid = false;
    double prev_bpm = bpm;
    int prev_sign = sign;
    uint8_t prev_planets = planets;
    int32_t prev_hold_length = -1;
    double prev_hold_dist = 0.0;
    double prev_pause_beats = 0.0;

    auto wrap360_pos = [](double d) {
        double r = std::fmod(d, 360.0);
        return (r < 0.0) ? (r + 360.0) : r;
    };

    std::stable_sort(holds.begin(), holds.end(), [](const HoldEv& a, const HoldEv& b) { return a.floor < b.floor; });
    // HORB0077：SetPlanetRotation / ScaleMargin 逐砖状态（初值取 MiscSettings，原版 scnGame.cs:304-306）
    std::stable_sort(raw_planet_eases.begin(), raw_planet_eases.end(),
                     [](const RawPlanetEaseEv& a, const RawPlanetEaseEv& b) { return a.floor < b.floor; });
    std::stable_sort(raw_scale_margins.begin(), raw_scale_margins.end(),
                     [](const RawScaleMarginEv& a, const RawScaleMarginEv& b) { return a.floor < b.floor; });
    std::stable_sort(raw_scale_radii.begin(), raw_scale_radii.end(), cmp_floor);
    size_t pe_i = 0, sm_i = 0, sr_i = 0;
    EaseType cur_planet_ease = out.settings.planet_ease;
    int32_t cur_planet_ease_parts = std::max(1, out.settings.planet_ease_parts);
    uint8_t cur_planet_ease_behavior = out.settings.planet_ease_behavior;
    double cur_margin_scale = 1.0;
    uint8_t cur_stick = out.settings.stick_to_floors;
    float cur_radius_scale = 1.0f;
    // 6.573：ScaleRadius 的累积回退偏移（对照 scnGame.cs:639 的 zero）
    double scale_off_x = 0.0, scale_off_y = 0.0;
    size_t sp_i = 0, mp_i = 0, pa_i = 0, fr_i = 0, pt_i = 0, ct_i = 0, hd_i = 0, rc_i = 0, hl_i = 0;
    for (size_t i = 0; i <= N; ++i) {
        int32_t fl = static_cast<int32_t>(i);
        double entry_deg = 180.0;
        int64_t dt_ns = 0;

        if (i >= 1) {
            const double rad = prev_exit_deg * (PI / 180.0);
            // 6.573：原版砖距恒为 1 格（InstantiateFloatFloors 里 radius=tileSize 固定），
            //   ScaleRadius 不改进砖距、只在后面累加回退偏移（scnGame.cs:639）。这里只留 hold 位移。
            const double step_dist = 1.0 + prev_hold_dist;
            cur_x += step_dist * std::cos(rad);
            cur_y += step_dist * std::sin(rad);
            entry_deg = wrap360_pos(prev_exit_deg + 180.0);

            if (i == 1) {
                // SRC: scrLevelMaker.cs:617-621 —— floor[1].entryTime = (countdownTicks - 1)*beat0 + sweep_time(floor[0])
                double deg0 = (prev_sign == 1)
                    ? wrap360_pos(prev_start_deg - prev_exit_deg)
                    : wrap360_pos(prev_exit_deg - prev_start_deg);
                if (deg0 <= 1e-4) deg0 = 360.0;
                const int64_t cd_pre_ns = ho::time::countdown_ns(
                    static_cast<double>(out.settings.bpm), pitch_mul,
                    static_cast<double>(out.settings.countdown_ticks) - 1.0);
                const int64_t f0_step_ns = prev_is_mid
                    ? 0
                    : ho::time::sweep_step_ns(deg0, prev_bpm, pitch_mul, prev_hold_length, prev_pause_beats);
                dt_ns = std::max<int64_t>(0, cd_pre_ns + f0_step_ns);
                cur_t_ns = dt_ns;
            } else if (prev_is_mid) {
                dt_ns = 0;
            } else {
                double deg = (prev_sign == 1)
                    ? wrap360_pos(prev_start_deg - prev_exit_deg)
                    : wrap360_pos(prev_exit_deg - prev_start_deg);
                if (deg <= 1e-4) deg = 360.0;
                // 6.561：扫过时长归时间系统（systems\time\time.cpp），算式与原来逐位一致
                dt_ns = ho::time::sweep_step_ns(deg, prev_bpm, pitch_mul, prev_hold_length, prev_pause_beats);
                cur_t_ns += dt_ns;
            }

            pidx = (prev_is_mid && prev_planets > 2)
                ? (pidx - 1 + plen) % plen
                : (pidx + 1) % plen;
        }

        uint8_t icons = ICON_NONE;
        if (twirl_parity[i]) {
            sign = -sign;
            icons |= ICON_TWIRL;
        }

        while (sp_i < setspeeds.size() && setspeeds[sp_i].floor < fl) sp_i++;
        const size_t sp_begin = sp_i;
        while (sp_i < setspeeds.size() && setspeeds[sp_i].floor == fl) sp_i++;
        const size_t sp_end = sp_i;
        while (mp_i < multiplanets.size() && multiplanets[mp_i].floor < fl) mp_i++;
        while (mp_i < multiplanets.size() && multiplanets[mp_i].floor == fl) {
            planets = multiplanets[mp_i].planets;
            icons |= (planets == 3) ? ICON_THREE_PLANETS : ICON_TWO_PLANETS;
            mp_i++;
        }
        if (planets == 3 && plen == 2) {
            for (int k = 2; k > pidx; --k) plist[k] = plist[k - 1];
            plist[pidx] = 2;
            plen = 3;
            ++pidx;
        } else if (planets == 2 && plen == 3) {
            int rem = (pidx - 1 + plen) % plen;
            for (int k = rem; k < plen - 1; ++k) plist[k] = plist[k + 1];
            plen = 2;
            if (rem < pidx) --pidx;
        }
        // 6.648：本砖是不是 midspin（angleData==999）—— Pause/FreeRoam 的原版门控都要它，
        //   原来这个判断在砖体落库处（原 3650 行）才出现，门控只能提前自己算一遍。
        const bool this_is_mid = (i < N) && (raw_angles[i] == 999.0);
        double pause_beats = 0.0;
        int32_t pause_ticks = 0;
        int8_t pause_corr = -1;
        // SRC: scnGame.cs:1149-1161 —— `if (nextfloor != null && !midSpin)` 才写 extraBeats /
        //   countdownTicks / angleCorrectionType；否则这条 Pause 在播放侧完全无效（只有图标还亮）。
        const bool pause_effective = (i < N) && !this_is_mid;
        while (pa_i < pauses.size() && pauses[pa_i].floor < fl) pa_i++;
        while (pa_i < pauses.size() && pauses[pa_i].floor == fl) {
            const auto& pz = pauses[pa_i];
            if (pause_effective) {
                if (pz.duration_beats > 0.0) pause_beats += pz.duration_beats;
                pause_ticks = (pz.countdown_ticks > 0) ? pz.countdown_ticks : 0;
                pause_corr = pz.angle_correction;
            }
            icons |= ICON_PAUSE;
            pa_i++;
        }
        // HORB0077：SetPlanetRotation（状态延续）与 ScaleMargin（原版 scnGame.cs:632/635-637）
        while (pe_i < raw_planet_eases.size() && raw_planet_eases[pe_i].floor == fl) {
            cur_planet_ease = raw_planet_eases[pe_i].ease;
            cur_planet_ease_parts = std::max(1, raw_planet_eases[pe_i].parts);
            cur_planet_ease_behavior = raw_planet_eases[pe_i].behavior;
            pe_i++;
        }
        while (sm_i < raw_scale_margins.size() && raw_scale_margins[sm_i].floor == fl) {
            cur_margin_scale = static_cast<double>(raw_scale_margins[sm_i].scale_pct) / 100.0;
            sm_i++;
        }
        while (sr_i < raw_scale_radii.size() && raw_scale_radii[sr_i].floor == fl) {
            cur_radius_scale = std::max(1e-4f, static_cast<float>(raw_scale_radii[sr_i].scale / 100.0));
            sr_i++;
        }

        double just_dx = 0.0, just_dy = 0.0;
        double tile_scale = cur_scale, tile_opacity = cur_opacity, tile_rot = cur_rot;
        uint8_t tile_stick = cur_stick;
        while (pt_i < postracks.size() && postracks[pt_i].floor < fl) pt_i++;
        while (pt_i < postracks.size() && postracks[pt_i].floor == fl) {
            const auto& pt = postracks[pt_i];
            if (pt.has_stick) tile_stick = pt.stick;
            if (pt.just_this_tile) {
                just_dx += pt.dx;
                just_dy += pt.dy;
                if (pt.has_scale) tile_scale = pt.scale / 100.0;
                if (pt.has_opacity) tile_opacity = pt.opacity / 100.0;
                if (pt.has_rot) tile_rot = pt.rot;
            } else {
                cur_x += pt.dx;
                cur_y += pt.dy;
                if (pt.has_scale) tile_scale = cur_scale = pt.scale / 100.0;
                if (pt.has_opacity) tile_opacity = cur_opacity = pt.opacity / 100.0;
                if (pt.has_rot) tile_rot = cur_rot = pt.rot;
                if (pt.has_stick) cur_stick = pt.stick;
            }
            pt_i++;
        }
        uint32_t tile_color = cur_color;
        TrackStyle tile_style = cur_style;
        uint8_t tile_icon_outline = cur_icon_outline;
        while (ct_i < colortracks.size() && colortracks[ct_i].floor < fl) ct_i++;
        while (ct_i < colortracks.size() && colortracks[ct_i].floor == fl) {
            const auto& ct = colortracks[ct_i];
            if (ct.has_color) {
                tile_color = ct.color;
                if (!ct.just_this_tile) cur_color = ct.color;
            }
            if (ct.has_style) {
                tile_style = ct.style;
                if (!ct.just_this_tile) cur_style = ct.style;
            }
            if (ct.has_outline) {
                tile_icon_outline = ct.outline;
                if (!ct.just_this_tile) cur_icon_outline = ct.outline;
            }
            ct_i++;
        }
        uint32_t tile_seg = cur_seg;
        while (rc_i < raw_colors.size() && raw_colors[rc_i].floor < fl) rc_i++;
        while (rc_i < raw_colors.size() && raw_colors[rc_i].floor == fl) {
            const auto& rc = raw_colors[rc_i];
            auto resolve_tex_id = [&](int32_t prev_id) -> int32_t {
                if (!rc.has_tex) return prev_id;
                int32_t id = 0;
                if (!rc.tex.empty()) {
                    auto it = std::find(out.track_textures.begin(), out.track_textures.end(), rc.tex);
                    if (it == out.track_textures.end()) {
                        out.track_textures.push_back(rc.tex);
                        id = static_cast<int32_t>(out.track_textures.size());
                    } else {
                        id = static_cast<int32_t>(it - out.track_textures.begin()) + 1;
                    }
                }
                return id;
            };
            if (!rc.just_this_tile) {
                bool changed = false;
                if (rc.has_color1 && rc.color1 != cc_c1) { cc_c1 = rc.color1; changed = true; }
                if (rc.has_color2 && rc.color2 != cc_c2) { cc_c2 = rc.color2; changed = true; }
                if (rc.has_type) { cc_type = rc.type; changed = true; }
                if (rc.has_pulse) { cc_pulse = rc.pulse; changed = true; }
                if (rc.has_style) { cc_style = static_cast<TrackStyle>(rc.style); changed = true; }
                if (rc.has_anim_dur) { cc_dur = rc.anim_dur; changed = true; }
                if (rc.has_pulse_len) { cc_plen = rc.pulse_len; changed = true; }
                const int32_t id = resolve_tex_id(cc_tex);
                if (rc.has_tex && id != cc_tex) { cc_tex = id; changed = true; }
                if (rc.has_tex_scale && rc.tex_scale > 0.0f) { cc_tscale = rc.tex_scale; changed = true; }
                if (rc.has_glow) { cc_glow = rc.glow; changed = true; }
                if (changed) {
                    ColorSeg seg{};
                    seg.first = fl;
                    seg.start_of_change = fl;
                    seg.color1 = cc_c1;
                    seg.color2 = cc_c2;
                    seg.type = cc_type;
                    seg.pulse = cc_pulse;
                    seg.style = static_cast<uint8_t>(cc_style);
                    seg.anim_dur = cc_dur;
                    seg.pulse_len = cc_plen;
                    seg.tex_index = cc_tex;
                    seg.tex_scale = cc_tscale;
                    seg.glow = cc_glow;
                    out.color_segs.push_back(seg);
                    cur_seg = static_cast<uint32_t>(out.color_segs.size());
                    tile_seg = cur_seg;
                }
            } else {
                uint32_t tc_c1 = cc_c1, tc_c2 = cc_c2;
                uint8_t tc_type = cc_type, tc_pulse = cc_pulse;
                TrackStyle tc_style = cc_style;
                float tc_dur = cc_dur, tc_plen = cc_plen, tc_tscale = cc_tscale, tc_glow = cc_glow;
                int32_t tc_tex = cc_tex;
                bool changed = false;
                if (rc.has_color1 && rc.color1 != tc_c1) { tc_c1 = rc.color1; changed = true; }
                if (rc.has_color2 && rc.color2 != tc_c2) { tc_c2 = rc.color2; changed = true; }
                if (rc.has_type) { tc_type = rc.type; changed = true; }
                if (rc.has_pulse) { tc_pulse = rc.pulse; changed = true; }
                if (rc.has_style) { tc_style = static_cast<TrackStyle>(rc.style); changed = true; }
                if (rc.has_anim_dur) { tc_dur = rc.anim_dur; changed = true; }
                if (rc.has_pulse_len) { tc_plen = rc.pulse_len; changed = true; }
                const int32_t id = resolve_tex_id(tc_tex);
                if (rc.has_tex && id != tc_tex) { tc_tex = id; changed = true; }
                if (rc.has_tex_scale && rc.tex_scale > 0.0f) { tc_tscale = rc.tex_scale; changed = true; }
                if (rc.has_glow) { tc_glow = rc.glow; changed = true; }
                if (changed) {
                    ColorSeg seg{};
                    seg.first = fl;
                    seg.start_of_change = fl;
                    seg.color1 = tc_c1;
                    seg.color2 = tc_c2;
                    seg.type = tc_type;
                    seg.pulse = tc_pulse;
                    seg.style = static_cast<uint8_t>(tc_style);
                    seg.anim_dur = tc_dur;
                    seg.pulse_len = tc_plen;
                    seg.tex_index = tc_tex;
                    seg.tex_scale = tc_tscale;
                    seg.glow = tc_glow;
                    out.color_segs.push_back(seg);
                    tile_seg = static_cast<uint32_t>(out.color_segs.size());
                }
            }
            rc_i++;
        }
        while (hd_i < hides.size() && hides[hd_i].floor < fl) hd_i++;
        while (hd_i < hides.size() && hides[hd_i].floor == fl) {
            const auto& hd = hides[hd_i];
            if (hd.has_hide_icon) cur_hide_icon = hd.hide_icon;
            hd_i++;
        }

        // 6.573：ScaleRadius 的几何照 scnGame.cs:639 的 `zero` 累积偏移：
        //   zero += (sin e, cos e) * (-(s - 1))，e 是本砖 entry 方向。
        //   原版是 (sin,cos) 配 90-a 角度口径，我方是 (cos,sin) 配 a 口径，最终矢量相同。
        //   s=1 时增量为 0；s>1 本砖沿来向回退 (s-1) 格，并且这个回退一直传到后面所有砖。
        if (cur_radius_scale != 1.0f) {
            const double e_rad = entry_deg * (PI / 180.0);
            const double back = -(static_cast<double>(cur_radius_scale) - 1.0);
            scale_off_x += std::cos(e_rad) * back;
            scale_off_y += std::sin(e_rad) * back;
        }

        const bool is_mid = this_is_mid;  // 6.648：与 Pause/FreeRoam 门控共用同一个判断
        const double exit_deg = (i < N)
            ? (is_mid ? entry_deg : raw_angles[i])
            : wrap360_pos(entry_deg + 180.0);
        const double cur_start_deg = (planets == 3 && !prev_is_mid)
            ? wrap360_pos(entry_deg + (sign == 1 ? -60.0 : 60.0))
            : entry_deg;

        // SRC: scnGame.cs:1161-1166 —— FreeRoam 额外拍数 = max(ang_beats, duration - ang_beats)
        while (fr_i < freeroams.size() && freeroams[fr_i].floor < fl) fr_i++;
        while (fr_i < freeroams.size() && freeroams[fr_i].floor == fl) {
            const double d = freeroams[fr_i].duration_beats;
            if (i < N && !is_mid && d >= 2.0) {
                double deg_fr = (sign == 1)
                    ? wrap360_pos(cur_start_deg - exit_deg)
                    : wrap360_pos(exit_deg - cur_start_deg);
                if (deg_fr <= 1e-4) deg_fr = 360.0;
                const double ang_beats = deg_fr / 180.0;
                pause_beats += std::max(ang_beats, d - ang_beats);
            }
            fr_i++;
        }

        const double old_bpm = bpm;
        double tile_bpm = bpm;
        if (sp_begin < sp_end) {
            bool has_nonzero_ao = false;
            for (size_t k = sp_begin; k < sp_end; ++k) {
                if (std::abs(setspeeds[k].angle_offset) > 1e-6) { has_nonzero_ao = true; break; }
            }
            if (!has_nonzero_ao) {
                for (size_t k = sp_begin; k < sp_end; ++k) {
                    if (setspeeds[k].is_mult) bpm *= setspeeds[k].val;
                    else if (setspeeds[k].val > 1e-6) bpm = setspeeds[k].val;
                    bpm = std::max(1e-6, bpm);
                }
                tile_bpm = bpm;
            } else {
                // SRC: scnGame.cs:1211-1267 —— 同砖带 angleOffset 的分段变速求等效 BPM
                double deg_this = (sign == 1)
                    ? wrap360_pos(cur_start_deg - exit_deg)
                    : wrap360_pos(exit_deg - cur_start_deg);
                if (deg_this <= 1e-4) deg_this = 360.0;
                std::vector<double> aos;
                aos.reserve(sp_end - sp_begin);
                for (size_t k = sp_begin; k < sp_end; ++k) aos.push_back(setspeeds[k].angle_offset);
                std::sort(aos.begin(), aos.end());
                aos.erase(std::unique(aos.begin(), aos.end(), [](double a, double b) { return std::abs(a - b) <= 1e-6; }), aos.end());

                // 这里的秒数是**乐谱秒**（pitch=1 口径）：最后折回等效 bpm，再由 sweep_step_ns 乘 pitch，
                // 所以只借 beat_s(bpm, 1.0) 这一式，不把 pitch 带进来。
                double total_s = (aos[0] / 180.0) * ho::time::beat_s(bpm, 1.0);
                double run_bpm = bpm;
                bool has_mid_ao = false;
                for (size_t idx = 0; idx < aos.size(); ++idx) {
                    const double ao = aos[idx];
                    const double next_ao = (idx + 1 < aos.size()) ? aos[idx + 1] : deg_this;
                    double seg_bpm = run_bpm;
                    bool last_is_bpm = false;
                    double last_bpm_val = seg_bpm;
                    for (size_t k = sp_begin; k < sp_end; ++k) {
                        if (std::abs(setspeeds[k].angle_offset - ao) <= 1e-6) {
                            last_is_bpm = (setspeeds[k].is_mult == 0);
                            if (last_is_bpm) last_bpm_val = setspeeds[k].val;
                        }
                    }
                    if (last_is_bpm && last_bpm_val > 1e-6) {
                        seg_bpm = last_bpm_val;
                    } else {
                        for (size_t k = sp_begin; k < sp_end; ++k) {
                            if (std::abs(setspeeds[k].angle_offset - ao) <= 1e-6) {
                                if (setspeeds[k].is_mult == 0) {
                                    if (setspeeds[k].val > 1e-6) seg_bpm = setspeeds[k].val;
                                } else {
                                    seg_bpm *= setspeeds[k].val;
                                }
                            }
                        }
                    }
                    seg_bpm = std::max(1e-6, seg_bpm);
                    total_s += ((next_ao - ao) / 180.0) * ho::time::beat_s(seg_bpm, 1.0);
                    if (ao > 0.0 && ao <= deg_this) has_mid_ao = true;
                    run_bpm = seg_bpm;
                }
                bpm = run_bpm;
                tile_bpm = (has_mid_ao && total_s > 1e-9)
                    ? std::max(1e-6, (60.0 / total_s) * (deg_this / 180.0))
                    : bpm;
            }
            if (old_bpm > 1e-6) {
                const double rel = (tile_bpm - old_bpm) / old_bpm;
                const double abs_rel = std::fabs(rel);
                if (abs_rel > 0.05) {
                    if (rel > 0.0) {
                        icons |= ICON_SPEED_UP;
                        if (abs_rel >= 1.05) icons |= ICON_SPEED_DOUBLE;
                    } else {
                        icons |= ICON_SPEED_DOWN;
                        if (1.0 - abs_rel <= 0.45) icons |= ICON_SPEED_DOUBLE;
                    }
                }
            }
        }

        Tile& t = out.tiles[i];
        t.x = cur_x + scale_off_x + just_dx;
        t.y = cur_y + scale_off_y + just_dy;
        t.bpm = sign * tile_bpm;
        t.t_ns = cur_t_ns;
        t.dt_ns = dt_ns;
        t.angle_deg = static_cast<float>(exit_deg);
        t.start_deg = static_cast<float>((i == 0) ? entry_deg : prev_start_deg);
        t.scale = static_cast<float>(tile_scale);
        t.opacity = static_cast<float>(tile_opacity);
        t.hold_tiles = 0.0f;
        t.hold_flags = 0;
        t.hold_length = -1;
        if (prev_hold_length >= 0) {
            t.hold_flags |= (prev_hold_length == 0) ? 2 : 4;
        }
        int32_t cur_hold_length = -1;
        double cur_hold_dist = 0.0;
        while (hl_i < holds.size() && holds[hl_i].floor < fl) hl_i++;
        if (hl_i < holds.size() && holds[hl_i].floor == fl && i < N && !is_mid && holds[hl_i].duration >= 0) {
            const auto& he = holds[hl_i];
            const double deg_moved = (sign == 1)
                ? wrap360_pos(entry_deg - exit_deg)
                : wrap360_pos(exit_deg - entry_deg);
            const bool is_degen = (deg_moved < 1e-3 || deg_moved > 360.0 - 1e-3);
            cur_hold_length = he.duration;
            cur_hold_dist = is_degen ? 0.0 : (static_cast<double>(he.duration * 2 + 1) * he.dist_mult);
            t.hold_length = static_cast<int16_t>(he.duration);
            t.hold_tiles = static_cast<float>(cur_hold_dist);
            if (he.landing_anim) t.hold_flags |= 1;
        }
        t.rot_deg = static_cast<float>(tile_rot);
        t.planets = planets;
        t.is_midspin = is_mid ? 1 : 0;
        t.icon_flags = icons;
        t.pivot_parity = plist[pidx];
        t.track_color = tile_color;
        t.track_style = static_cast<uint8_t>(tile_style);
        t.hide_icon = cur_hide_icon;
        t.color_seg = tile_seg;
        t.chir = static_cast<int8_t>(sign);
        t.planet_ease = static_cast<uint8_t>(cur_planet_ease);
        t.planet_ease_parts = static_cast<uint8_t>(std::clamp(cur_planet_ease_parts, 1, 128));
        t.planet_ease_behavior = cur_planet_ease_behavior;
        t.icon_outline = tile_icon_outline;
        t.margin_scale = static_cast<float>(cur_margin_scale);
        t.stick_to_floor = tile_stick;
        t.radius_scale = cur_radius_scale;
        t.extra_beats = static_cast<float>(pause_beats);
        // 6.648：Pause 的 countdownTicks / angleCorrectionDir 逐砖落库（原版 floor.countdownTicks /
        //   floor.angleCorrectionType）。countdownTicks 由音频侧排"暂停末尾倒数击打"，
        //   angleCorrection 只是原版 cosmetic tween 的方向，本引擎连续模型里不做补正（见台账 6.648）。
        t.pause_ticks = pause_ticks;
        t.pause_corr = pause_corr;

        prev_exit_deg = exit_deg;
        prev_start_deg = cur_start_deg;
        prev_is_mid = is_mid;
        prev_bpm = tile_bpm;
        prev_sign = sign;
        prev_planets = planets;
        prev_hold_length = cur_hold_length;
        prev_hold_dist = cur_hold_dist;
        prev_pause_beats = pause_beats;
    }

    out.total_duration_ns = cur_t_ns;

    if (EngineConfig::get().tdbg) {
        for (size_t i = 0; i < out.tiles.size(); ++i)
            std::fprintf(stderr, "[Tdbg] %zu t=%.3f dt=%.3f x=%.3f y=%.3f pe=%u pparts=%u pbeh=%u ms=%.3f\n", i,
                         out.tiles[i].t_ns / 1e9, out.tiles[i].dt_ns / 1e9, out.tiles[i].x, out.tiles[i].y,
                         static_cast<unsigned>(out.tiles[i].planet_ease),
                         static_cast<unsigned>(out.tiles[i].planet_ease_parts),
                         static_cast<unsigned>(out.tiles[i].planet_ease_behavior),
                         static_cast<double>(out.tiles[i].margin_scale));
        std::fprintf(stderr, "[Tdbg] countdown=%.3f total=%.3f n=%zu\n",
                     out.countdown_ns / 1e9, out.total_duration_ns / 1e9, out.tiles.size());
    }

    // 6.310 试过按原版"补第 11 块独立门地板"，**已回退**：
    //   实测原版 Mod dumptimes = floors 11、entryTime 0,4,5,…,13 —— 那是"起始砖(pad) + 10 个角度砖"，
    //   第 11 块是**门**但位置是 x=15.0（世界），时间 13.0；我方缺的是**开头那块 pad**（起始砖 0%），
    //   不是结尾少一块。硬在结尾 append 一块的实测后果：门不再绘制（rails 到 10.0 之外），
    //   总时长被推到 14.0（比原版多一拍），所以撤掉。补齐顺序应为：先做起始砖 → 再把门放到 x=15.0。

    // ---------- 砖块出现/消失动画区间 ----------
    // 照原版 scnGame L321-326 / L466-483 / L666-670 的状态机：
    //   状态从事件砖一直延续到下一个 AnimateTrack 之前；beatsAhead/behind 在事件处
    //   乘 (本砖速度/事件速度) 换成 tile 数、再乘本砖拍长，化简 == beats * 事件拍长。
    //   flag_ap 复刻原版 flag2：事件里没写 trackAnimation 时用"上一次事件的速度"换算。
    if (!out.tiles.empty() && (!raw_anims.empty() || out.settings.track_animation ||
                               out.settings.track_disappear_animation)) {
        const size_t N2 = out.tiles.size();
        std::stable_sort(raw_anims.begin(), raw_anims.end(),
                         [](const RawAnimEv& a, const RawAnimEv& b) { return a.floor < b.floor; });
        uint8_t cur_ap = out.settings.track_animation;
        uint8_t cur_dp = out.settings.track_disappear_animation;
        float cur_ba = static_cast<float>(out.settings.track_beats_ahead);
        float cur_bb = static_cast<float>(out.settings.track_beats_behind);
        bool flag_ap = true;
        double bpm_lvl = std::abs(out.settings.bpm);
        if (bpm_lvl < 1e-6) bpm_lvl = 100.0;
        double bpm6 = bpm_lvl, bpm5 = bpm_lvl;   // 事件速度 / 上一次事件速度
        int32_t seg_first = -1;
        uint8_t s_ap = 0, s_dp = 0;
        float s_ba = 0.0f, s_bb = 0.0f;
        int64_t s_beat_ev = 0;
        auto push_seg = [&](int32_t last) {
            if (seg_first < 0 || last < seg_first || (!s_ap && !s_dp)) return;
            AnimSeg g{};
            g.first = seg_first;
            g.last = last;
            g.beat_ev_ns = s_beat_ev;
            g.beats_ahead = s_ba;
            g.beats_behind = s_bb;
            g.type_appear = s_ap;
            g.type_disp = s_dp;
            out.anim_segs.push_back(g);
        };
        size_t ei = 0;
        for (size_t i = 0; i < N2; ++i) {
            bool changed = false;
            while (ei < raw_anims.size()) {
                int32_t fl = raw_anims[ei].floor;
                if (fl < 0) fl = 0;
                if (static_cast<size_t>(fl) != i) break;
                const RawAnimEv& ev = raw_anims[ei];
                if (ev.has_ap) { cur_ap = ev.ap; cur_ba = ev.ba; }
                if (ev.has_dp) { cur_dp = ev.dp; cur_bb = ev.bb; }
                flag_ap = (ev.has_ap != 0);
                double ev_bpm = std::abs(out.tiles[i].bpm);
                if (ev_bpm < 1e-6) ev_bpm = bpm_lvl;
                bpm5 = bpm6;
                bpm6 = ev_bpm;
                changed = true;
                ++ei;
            }
            if (i == 0 || changed) {
                push_seg(static_cast<int32_t>(i) - 1);
                seg_first = static_cast<int32_t>(i);
                s_ap = cur_ap; s_dp = cur_dp; s_ba = cur_ba; s_bb = cur_bb;
                const double ref = flag_ap ? bpm6 : bpm5;
                // 6.640：动画段的拍长也是**真实时间**（要跟 t_ns/now 比），必须含 pitch ——
                //   旧式 `60e9/ref` 少了 pitch，pitch != 100% 时 appear/disappear 的 lead 与 dur
                //   会按 1/pitch 缩放错，而砖时轴与 MoveTrack 时长都含 pitch。
                s_beat_ev = (ref > 1e-6) ? static_cast<int64_t>(ho::time::beat_ns(ref, pitch_mul)) : 0;
            }
        }
        push_seg(static_cast<int32_t>(N2) - 1);
    }

    // Expand RepeatEvents (both Beat and Floor modes)
    if (!raw_repeats.empty()) {
        auto expand_vec = [&](auto& vec) {
            const size_t orig_sz = vec.size();
            for (const auto& rep : raw_repeats) {
                if (rep.tag.empty()) continue;
                for (size_t i = 0; i < orig_sz; ++i) {
                    const auto& ev = vec[i];
                    if (ev.floor != rep.floor || !has_tag_token(ev.event_tag, rep.tag)) continue;
                    if (rep.is_floor) {
                        const int32_t cnt = std::clamp(rep.floor_count, 0, static_cast<int32_t>(N));
                        // 6.548：Floor 型步长 = gapLength 本身，不是 gapLength+1。
                        // SRC: scnGame.cs:1047-1052 `num35 = scrFloor3.seqID + num * num34`（num34=gapLength、num=0..floorCount）。
                        //   实测：N_intro.adofai 的 {floorCount:18,gapLength:1} 副本铺在 floor 1..19 每一块砖上，
                        //   旧式 1+gap 让副本落到 1,3,5…，奇数号砖整段丢位移（t=6.0 砖1/3/5 差 −2.00）。
                        //   gapLength 缺省(=0) 按 1 处理：原版会把 copies 全压在同一个砖上，与本实现取 1 的可见结果一致。
                        const int32_t step = std::max(1, rep.gap_length);
                        for (int32_t r = 1; r <= cnt; ++r) {
                            const int32_t dst_fl = rep.floor + r * step;
                            if (dst_fl > static_cast<int32_t>(N)) break;
                            auto copy = vec[i];
                            copy.floor = dst_fl;
                            vec.push_back(std::move(copy));
                        }
                    } else {
                        // SRC: scnGame.cs:1758 `for (int num6=0; num6<=num4; num6++)`
                        int32_t cnt = std::clamp(rep.repetitions, 0, 4096);
                        for (int32_t r = 1; r <= cnt; ++r) {
                            auto copy = vec[i];
                            copy.angle_offset += static_cast<double>(r) * rep.interval * 180.0;
                            vec.push_back(std::move(copy));
                        }
                    }
                }
            }
        };
        expand_vec(raw_cams);
        expand_vec(raw_flashes);
        expand_vec(raw_shakes);
        expand_vec(raw_blooms);
        expand_vec(raw_moves);
        expand_vec(raw_recolors);
        expand_vec(raw_filters);
        expand_vec(raw_move_decos);
        expand_vec(raw_bgs);
        expand_vec(raw_screen_tiles);
        expand_vec(raw_halls);
        expand_vec(raw_sounds);
        if (!std::is_sorted(raw_cams.begin(), raw_cams.end(), cmp_floor)) std::stable_sort(raw_cams.begin(), raw_cams.end(), cmp_floor);
    }

    // SetConditionalEvents 非完美槽位门控：即使谱面没有任何 RepeatEvents 也必须执行
    if (!raw_conds.empty()) {
        std::unordered_map<int32_t, std::vector<std::string>> cond_tags;
        auto none_tag = [](const std::string& s) { return s.empty() || s == "NONE"; };
        for (const auto& rc : raw_conds) {
            auto& dst = cond_tags[rc.floor];
            const std::string& e_tag  = none_tag(rc.early)      ? rc.hit_tag    : rc.early;
            const std::string& l_tag  = none_tag(rc.late)       ? rc.hit_tag    : rc.late;
            const std::string& ve_tag = none_tag(rc.very_early) ? rc.barely_tag : rc.very_early;
            const std::string& vl_tag = none_tag(rc.very_late)  ? rc.barely_tag : rc.very_late;
            const std::string& tl_tag = none_tag(rc.too_late)   ? rc.miss       : rc.too_late;
            for (const std::string* p : {&e_tag, &l_tag, &ve_tag, &vl_tag, &rc.too_early, &tl_tag, &rc.loss, &rc.oncp}) {
                if (!none_tag(*p)) dst.push_back(*p);
            }
        }
        auto is_gated = [&](int32_t f, const std::string& tag) {
            if (tag.empty()) return false;
            const auto it = cond_tags.find(f);
            if (it == cond_tags.end()) return false;
            for (const std::string& g : it->second) {
                if (has_tag_token(tag, g)) return true;
            }
            return false;
        };
        auto gate_vec = [&](auto& vec) {
            vec.erase(std::remove_if(vec.begin(), vec.end(),
                      [&](const auto& ev) { return is_gated(ev.floor, ev.event_tag); }), vec.end());
        };
        gate_vec(raw_cams); gate_vec(raw_flashes); gate_vec(raw_shakes);
        gate_vec(raw_bgs); gate_vec(raw_blooms); gate_vec(raw_moves);
        gate_vec(raw_recolors); gate_vec(raw_filters); gate_vec(raw_move_decos);
        gate_vec(raw_screen_tiles); gate_vec(raw_halls); gate_vec(raw_sounds);
    }

    // ---- RecolorTrack 的 startTile/endTile 区间覆盖 ----
    // SRC: ADOFAI v15 的 RecolorTrack 是所有砖色/砖风格的常规入口，语义是"区间内每块砖"：
    //   startTile/endTile = [offset, ThisTile|Start|End]，区间内砖用该事件的 color/style。
    //   上面的 tiles 循环只实现了 ChangeTrack 的「单点 + 从此往后」累积语义，
    //   所以此前 RecolorTrack 只被当作 tag 事件（tagged_actions）处理，静态砖色完全没吃到它
    //   —— SUPERMIX 的「tile 0..512 = Blink/Neon」就因此整段丢掉了 Neon 线框。
    // 这里按区间逐砖覆盖（事件顺序 = 后者覆盖前者），不改任何已有 ChangeTrack 路径。
    // 段参数：RecolorTrack 与 ChangeTrack 共用 trackColor* 那一组字段
    //   （ffxRecolorFloorPlus.cs:137-151），所以 Blink 双色 / 色波 / animDuration 也要一起写进 ColorSeg，
    //   否则砖面永远只画 color1（原版 scrFloor.Update:1244-1288 用的是整组）。
    // 分工：本段只做「静态烘焙」——type=0 且 duration≤0 时把颜色直接写进砖；duration>0 的线性
    //   过渡、Stripes 的双色交替与 type≥2 的五类波形都留给渲染端的运行时 u（6.642/6.643/6.645）。
    const size_t n_tiles = out.tiles.size();
    static const bool no_recolor_apply = EngineConfig::get().norc;   // 诊断：关掉 RecolorTrack 区间覆盖（含 ColorSeg）
    std::vector<uint32_t> rc_color_segs(raw_recolors.size(), 0);
    for (size_t rc_idx = 0; rc_idx < raw_recolors.size(); ++rc_idx) {
        if (no_recolor_apply) break;
        const auto& rc = raw_recolors[rc_idx];
        if (!rc.has_color && !rc.has_style && !rc.has_color2 && !rc.has_type &&
            !rc.has_pulse && !rc.has_anim_dur && !rc.has_pulse_len) continue;
        auto ref = [&](int32_t off, uint8_t rel) -> int32_t {
            if (rel == 0) return rc.floor + off;
            if (rel == 1) return off;
            return static_cast<int32_t>(n_tiles - 1) + off;
        };
        int32_t s = std::clamp(ref(rc.start_off, rc.start_rel), 0, static_cast<int32_t>(n_tiles - 1));
        int32_t e = std::clamp(ref(rc.end_off, rc.end_rel), 0, static_cast<int32_t>(n_tiles - 1));
        if (s > e) std::swap(s, e);

        // 只有真需要「色波」时才建 ColorSeg。Single(0)/Stripes(1) 若也建段，渲染端会整段按段的静态
        //   色上色，`active_recolors` 的 u 只被用来插 glow ⇒ duration>0 的换色会**立刻跳到终值**
        //   （track_recolor_probe 实测：真值 1 s 内 G 从 235 渐降到 153，我方在事件时刻当帧就变红）。
        //   原版 scrFloor.ColorFloor 是「先切 type/style，再起一条从当前色到目标的 DOTween」
        //   （ffxRecolorFloorPlus.cs:112-119：Single/Stripes 才 TweenColor，Glow/Blink/Switch/Rainbow/Volume
        //   是 SetColor(white) + 直接赋色 = 瞬间）⇒ 段只留给后五类，Single/Stripes 走运行时的线性 u。
        const uint8_t type_eff = rc.has_type ? rc.type : out.settings.track_color_type;
        const bool need_seg = ((rc.has_color2 || rc.has_type) && type_eff != 0 && type_eff != 1);
        uint32_t seg_idx = 0;
        if (need_seg) {
            ColorSeg g{};
            g.first = s;
            g.start_of_change = rc.floor;
            g.color1 = rc.has_color ? rc.color : out.settings.track_color;
            g.color2 = rc.has_color2 ? rc.color2 : out.settings.sec_track_color;
            g.anim_dur = rc.has_anim_dur ? rc.anim_dur : out.settings.track_anim_dur;
            g.pulse_len = rc.has_pulse_len ? rc.pulse_len : out.settings.track_pulse_len;
            if (!(g.pulse_len >= 1.0f)) g.pulse_len = 10.0f;
            if (!(g.anim_dur > 1e-4f)) g.anim_dur = 1.0f;
            g.type = rc.has_type ? rc.type : out.settings.track_color_type;
            g.pulse = rc.has_pulse ? rc.pulse : out.settings.track_pulse_type;
            g.style = rc.has_style ? rc.style : static_cast<uint8_t>(out.settings.track_style);
            g.tex_index = 0;
            g.tex_scale = 1.0f;
            g.glow = rc.has_glow ? rc.glow : 100.0f;
            out.color_segs.push_back(g);
            seg_idx = static_cast<uint32_t>(out.color_segs.size());
        }
        rc_color_segs[rc_idx] = seg_idx;

        // Stripes 的双色交替逐砖取决于 seqID，静态烘焙只能写单色 ⇒ 只给 Single 用；
        //   其余类型交给运行时（u=1 时立刻生效，dur=0 与原来等价）。
        if (type_eff == 0 && rc.floor == 0 && rc.angle_offset <= 0.0 && rc.duration_beats <= 0.0) {
            const int32_t step = 1 + std::max(0, rc.gap_length);
            for (int32_t k = s; k <= e; k += step) {
                auto& tk = out.tiles[static_cast<size_t>(k)];
                if (rc.has_color) tk.track_color = rc.color;
                if (rc.has_style) tk.track_style = rc.style;
                if (seg_idx) tk.color_seg = seg_idx;
            }
        }
    }

    // ---- 6.644：RecolorTrack 的「逐砖状态回落」----
    // 原版 ffxRecolorFloorPlus.Decode 用 `usedX = !evnt.disabled[X]`（LevelEvent.Decode 里
    //   `disabled[key] = !dict.ContainsKey(key)`），StartEffect 对**每块砖**缺键字段取
    //   `target.specialColorType / specialColor1 / specialColor2 / specialAnimDuration / specialPulseType`
    //   （ffxRecolorFloorPlus.cs:112-119）。这些 special* 是 scrFloor 上一次 ColorFloor 写进去的值
    //   ⇒ 缺键不是「回落到谱面 settings 默认」，而是「这块砖此刻是什么就保持什么」。
    //   这里按砖维护这份状态（初始 = 段色 / ChangeTrack 烘焙结果），供下面建事件时逐砖回落。
    struct TileColorState {
        uint32_t c1 = 0xFFFFFFFFu;
        uint32_t c2 = 0xFFFFFFFFu;
        uint8_t type = 0;
        uint8_t style = 0;
        int32_t start = 0;   // specialColorTypeStart（Stripes 奇偶基准）
        // 6.645：scrFloor 的 specialColorPulse / specialAnimDuration / specialPulseLength。
        //   原版 ColorFloor 无条件整组覆盖（L1799-1805），缺键时取这些既有值 —— 所以
        //   type≥2 的逐砖展开必须连波形参数一起继承，否则 Glow 会退化成"一帧到位"。
        uint8_t pulse = 0;
        float anim_dur = 1.0f;
        float pulse_len = 1.0f;
    };
    std::vector<TileColorState> rc_state(n_tiles);
    for (size_t i = 0; i < n_tiles; ++i) {
        TileColorState& st = rc_state[i];
        st.c1 = out.tiles[i].track_color;
        st.c2 = out.settings.sec_track_color;
        st.type = out.settings.track_color_type;
        st.style = out.tiles[i].track_style;
        st.start = static_cast<int32_t>(i);
        st.pulse = out.settings.track_pulse_type;
        st.anim_dur = static_cast<float>(out.settings.track_anim_dur);
        st.pulse_len = static_cast<float>(out.settings.track_pulse_len);
        const uint32_t segi = out.tiles[i].color_seg;
        if (segi > 0 && segi <= out.color_segs.size()) {
            const ColorSeg& g = out.color_segs[segi - 1];
            st.c1 = g.color1;
            st.c2 = g.color2;
            st.type = g.type;
            st.style = g.style;
            st.start = g.start_of_change;
            st.pulse = g.pulse;
            st.anim_dur = g.anim_dur;
            st.pulse_len = g.pulse_len;
        }
    }

    out.camera_events.reserve(raw_cams.size());
    for (const auto& rc : raw_cams) {
        size_t fl = (rc.floor < 0) ? 0 : (static_cast<size_t>(rc.floor) >= n_tiles ? n_tiles - 1 : static_cast<size_t>(rc.floor));
        out.tiles[fl].icon_flags |= ICON_CAMERA;
        double abs_bpm = std::abs(out.tiles[fl].bpm);
        if (abs_bpm < 1e-6) abs_bpm = 100.0;
        // 6.640：每拍纳秒归时间系统（原来是第 2 份自算式，与 floor_time_info 各写一遍）
        const double beat_ns = ho::time::beat_ns(abs_bpm, pitch_mul);
        int64_t ao_ns = static_cast<int64_t>((rc.angle_offset / 180.0) * beat_ns);
        CameraEvent ce{};
        ce.floor = static_cast<int32_t>(fl);
        ce.t_ns = out.tiles[fl].t_ns + ao_ns;
        ce.duration_ns = static_cast<int64_t>(rc.duration_beats * beat_ns);
        ce.relative_to = rc.rel;
        ce.ease = rc.ease;
        ce.has_pos = rc.has_pos;
        ce.has_rot = rc.has_rot;
        ce.has_zoom = rc.has_zoom;
        ce.pos_x = rc.pos_x;
        ce.pos_y = rc.pos_y;
        ce.rot = rc.rot;
        ce.zoom = rc.zoom;
        out.camera_events.push_back(ce);
    }

    // **必须按绝对起始时间排序**（同刻保持文件顺序）。
    // 原版 ffxPlusBase 是「每个事件在自己的 StartTime 上启动一条 DOTween」，与列表顺序无关；
    // 而我们是顺序游标（`while (evs[idx].t_ns <= t) ...`），列表一旦乱序就会把「时间更早但排在后面」
    // 的事件压到光标追上时才处理 —— 本谱 floor 4325/4352 的 MoveCamera 在 JSON 里就是 8 条乱序
    // （t = 86.2261/86.4631/86.7002/86.9372 的 dur0 与 dur16 交错排列），乱序导致 86.56 的 zoom
    // 被「迟到 0.24 s 的 dur0 zoom=311」反复踩回 311（实测 86.55/86.70/86.90 全是 311、原版 366）。
    std::stable_sort(out.camera_events.begin(), out.camera_events.end(),
                     [](const CameraEvent& a, const CameraEvent& b) { return a.t_ns < b.t_ns; });

    // HYPERORBIT_CAMDBG=86.0,87.4 —— 打印该时间窗内的相机事件真值（排位/时长/字段），
    // 用于钉「同一 floor 上 duration=0 + duration=N 的同 tag 对」到底有没有都进表。
    if (const char* e = EngineConfig::get().raw("HYPERORBIT_CAMDBG")) {
        double lo = 85.9, hi = 87.5;
        if (std::sscanf(e, "%lf,%lf", &lo, &hi) != 2) { lo = 85.9; hi = 87.5; }
        for (size_t i = 0; i < out.camera_events.size(); ++i) {
            const CameraEvent& c = out.camera_events[i];
            double t = c.t_ns / 1e9;
            bool in_win = (t >= lo && t <= hi);
            bool in_fl = (c.floor >= 4290 && c.floor <= 4420);
            if (!in_win && !in_fl) continue;            std::fprintf(stderr, "[CamEv] i=%zu t=%.4f fl=%d dur=%.4f pos=%d rot=%d(%.2f) zoom=%d(%.1f) rel=%d ease=%d\n",
                         i, t, c.floor, c.duration_ns / 1e9, static_cast<int>(c.has_pos),
                         c.has_rot ? 1 : 0, c.rot, c.has_zoom ? 1 : 0, c.zoom,
                         static_cast<int>(c.relative_to), static_cast<int>(c.ease));
        }
    }

    auto floor_time_info = [&](int32_t raw_fl, double ao_deg, double dur_beats, int64_t& t_ns_out, int64_t& dur_ns_out, int32_t& clamped_fl) {
        size_t fl = (raw_fl < 0) ? 0 : (static_cast<size_t>(raw_fl) >= n_tiles ? n_tiles - 1 : static_cast<size_t>(raw_fl));
        clamped_fl = static_cast<int32_t>(fl);
        double abs_bpm = std::abs(out.tiles[fl].bpm);
        if (abs_bpm < 1e-6) abs_bpm = 100.0;
        // 6.640：每拍纳秒归时间系统（唯一实现 ho::time::beat_ns；截断语义保留在调用点）
        const double beat_ns = ho::time::beat_ns(abs_bpm, pitch_mul);
        // SRC: ffxPlusBase.cs:119 `startTime = component.entryTime + (degreeOffset / 180f) * (60f / (bpm * component.speed))`
        //   已按反编译源码确认：原版即是单砖 bpm*speed 口径（无跨砖累加），与下面 ao_ns 完全一致。
        int64_t ao_ns = static_cast<int64_t>((ao_deg / 180.0) * beat_ns);
        t_ns_out = out.tiles[fl].t_ns + ao_ns;
        dur_ns_out = std::max<int64_t>(0, static_cast<int64_t>(dur_beats * beat_ns));
    };

    auto resolve_tile_ref = [&](int32_t base_fl, int32_t off, uint8_t rel) -> int32_t {
        int32_t r = off;
        if (rel == 0) r = base_fl + off;
        else if (rel == 1) r = off;
        else r = static_cast<int32_t>(n_tiles - 1) + off;
        return std::clamp(r, 0, static_cast<int32_t>(n_tiles - 1));
    };

    auto cmp_t = [](const auto& a, const auto& b) { return a.t_ns < b.t_ns; };
    auto dur_from_beats = [&](int32_t raw_fl, double beats) -> int64_t {
        int64_t t = 0, d = 0; int32_t fl = 0;
        floor_time_info(raw_fl, 0.0, beats, t, d, fl);
        return d;
    };

    out.flash_events.reserve(raw_flashes.size());
    for (const auto& rf : raw_flashes) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rf.floor, rf.angle_offset, rf.duration_beats, t_ns, dur_ns, fl);
        out.flash_events.push_back({t_ns, dur_ns, rf.start_color, rf.end_color, static_cast<float>(rf.start_opacity / 100.0), static_cast<float>(rf.end_opacity / 100.0), rf.plane, rf.ease, {0, 0}});
    }
    if (!std::is_sorted(out.flash_events.begin(), out.flash_events.end(), cmp_t)) std::stable_sort(out.flash_events.begin(), out.flash_events.end(), cmp_t);

    out.shake_events.reserve(raw_shakes.size());
    for (const auto& rs : raw_shakes) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rs.floor, rs.angle_offset, rs.duration_beats, t_ns, dur_ns, fl);
        out.shake_events.push_back({t_ns, dur_ns, static_cast<float>(rs.strength), static_cast<float>(rs.intensity), rs.fade_out, rs.ease, {0, 0}});
    }
    if (!std::is_sorted(out.shake_events.begin(), out.shake_events.end(), cmp_t)) std::stable_sort(out.shake_events.begin(), out.shake_events.end(), cmp_t);

    out.bg_color_events.reserve(raw_bgs.size());
    for (const auto& rb : raw_bgs) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rb.floor, rb.angle_offset, 0.0, t_ns, dur_ns, fl);
        out.bg_color_events.push_back({t_ns, rb.color, rb.has_image ? 1u : 0u,
                                       rb.image_id, rb.image_color, rb.display_mode, rb.lock_rot,
                                       rb.loop_bg, rb.scaling, rb.orig_w, rb.orig_h,
                                       rb.image_smoothing, rb.parallax_x, rb.parallax_y});
    }
    if (!std::is_sorted(out.bg_color_events.begin(), out.bg_color_events.end(), cmp_t)) std::stable_sort(out.bg_color_events.begin(), out.bg_color_events.end(), cmp_t);

    // 粒子发射器的开火时刻：autoPlay=true → 0 秒；否则取最早匹配的 SetParticle(Start)；
    // 一个都没匹配上就当作永不发射（原版里这种发射器就是静默的）。
    {
        auto tag_hit = [](const std::string& deco_tags, const std::string& ev_tags) {
            size_t i = 0;
            while (i < ev_tags.size()) {
                while (i < ev_tags.size() && ev_tags[i] == ' ') ++i;
                size_t j = i;
                while (j < ev_tags.size() && ev_tags[j] != ' ') ++j;
                if (j > i) {
                    std::string one = deco_tags;   // 两边都是空格分隔的多 tag 串，任意一个重合即命中
                    std::string target = ev_tags.substr(i, j - i);
                    size_t k = 0;
                    while (k < one.size()) {
                        while (k < one.size() && one[k] == ' ') ++k;
                        size_t l = k;
                        while (l < one.size() && one[l] != ' ') ++l;
                        if (l > k && one.compare(k, l - k, target) == 0) return true;
                        k = l;
                    }
                }
                i = j;
            }
            return false;
        };
        const float inv_ts = 1.0f / std::max(0.1f, out.settings.tile_size);
        for (auto& d : out.decorations) {
            d.crop_pivot_x *= inv_ts;
            d.crop_pivot_y *= inv_ts;
        }
        for (auto& d : out.decorations) {
            if (d.kind != 2) continue;
            // ---- 单位换算（vfx.cpp 粒子位置 rx,ry 为砖距单位，1 砖 = 1.0；p_spread/velocity 直接以砖距为单位）----
            // SRC: scrParticleDecoration.cs:168,177-178 乘 tileSize 仅因 Unity 世界坐标为 1 砖 = tileSize 单位。
            // 谱面里 62 个 AddParticle 全部是 autoPlay:false（实测），原版默认也是 false。
            // 无论 autoPlay 与否，Stop/Clear 都必须生效（之前 autoPlay 分支直接 continue，导致 p_stop 永远无效）。
            float first_start = -1.0f, stop = 1.0e9f;
            d.p_modes.clear();
            d.p_twens.clear();
            d.p_bursts.clear();
            for (const auto& sp : raw_setparticles) {
                if (!sp.active) continue;   // scnGame.cs:1015 active:false 的事件原版不执行
                if (sp.tag.empty()) continue;
                if (!tag_hit(d.tag, sp.tag)) continue;
                int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
                floor_time_info(sp.floor, sp.angle_offset, sp.duration_beats, t_ns, dur_ns, fl);
                const double t0 = static_cast<double>(t_ns) / 1e9;
                const double sec = static_cast<double>(t_ns) / 1e9;
                if (sp.mode == 0) {
                    if (first_start < 0.0f || sec < first_start) first_start = static_cast<float>(sec);
                } else if (sec < stop) {
                    stop = static_cast<float>(sec);
                }
                // SRC: ffxSetParticlePlus.cs:113-127 —— 三态时间线（同一 tag 可以反复 Start/Stop）
                d.p_modes.push_back({t0, sp.mode});
                // SRC: :128-241 —— 每个出现过的参数各自一条 DOTween（起点=事件时刻当前值，终点=to）
                const double dur = static_cast<double>(dur_ns) / 1e9;
                auto push = [&](uint8_t f, float to) { d.p_twens.push_back({t0, dur, f, sp.ease, to}); };
                // SRC: ffxSetParticlePlus.cs:286 `evnt.GetInt("emissionRate")` —— 原版取整
                if (sp.has_rate) push(PF_RATE, static_cast<float>(std::llround(sp.rate)));
                if (sp.has_life) push(PF_LIFE, static_cast<float>(sp.life));
                // SRC: ffxSetParticlePlus.cs:281 `ToRandomCurve(0.01f)` —— 补间目标是世界单位直径
                if (sp.has_size) {
                    push(PF_SIZE_LO, static_cast<float>(sp.size_lo * 0.01));
                    push(PF_SIZE_HI, static_cast<float>(sp.size_hi * 0.01));
                }
                if (sp.has_sol) {
                    // SRC: :160-165 sizeOverLifetime 是**非补间**直接赋值（size = curve），
                    //   所以按 dur=0 的瞬时切换处理，两条曲线端点各自一条。
                    d.p_twens.push_back({t0, 0.0, PF_SOL0, sp.ease, static_cast<float>(sp.sol0 / 100.0)});
                    d.p_twens.push_back({t0, 0.0, PF_SOL1, sp.ease, static_cast<float>(sp.sol1 / 100.0)});
                }
                if (sp.has_vel) {
                    push(PF_VX_MEAN, static_cast<float>(0.5 * (sp.vx0 + sp.vx1)));
                    push(PF_VX_HALF, static_cast<float>(0.5 * std::fabs(sp.vx1 - sp.vx0)));
                    push(PF_VY_MEAN, static_cast<float>(0.5 * (sp.vy0 + sp.vy1)));
                    push(PF_VY_HALF, static_cast<float>(0.5 * std::fabs(sp.vy1 - sp.vy0)));
                }
                if (sp.has_radius) push(PF_SPREAD, static_cast<float>(sp.radius));
                if (sp.has_max) push(PF_MAX, static_cast<float>(sp.maxp));
                // SRC: ffxSetParticlePlus.cs:287+224-227 —— 补间目标直接写 dec.simulationSpeed（**不除 100**），
                //   而 ResetParticle(:157) 建的是 发/100。原版这里就是不一致的，如实复刻。
                if (sp.has_sim) push(PF_SIM, static_cast<float>(sp.sim));
                if (sp.has_arc) push(PF_ARC, static_cast<float>(sp.arc));
                if (sp.has_color) {
                    auto ub = [](uint32_t c) { return static_cast<float>((c >> 16) & 0xFF); };
                    auto ug = [](uint32_t c) { return static_cast<float>((c >> 8) & 0xFF); };
                    auto ur = [](uint32_t c) { return static_cast<float>(c & 0xFF); };
                    auto ua = [](uint32_t c) { return static_cast<float>((c >> 24) & 0xFF); };
                    push(PF_C_R, ur(sp.color) / 255.0f);
                    push(PF_C_G, ug(sp.color) / 255.0f);
                    push(PF_C_B, ub(sp.color) / 255.0f);
                    push(PF_C_A, ua(sp.color) / 255.0f);
                }
                if (sp.has_shape) d.p_shape = sp.shape;
                if (sp.has_lockrot) d.lock_rot = sp.lock_rot;
                if (sp.has_lockscale) d.lock_scale = sp.lock_scale;
                if (sp.has_rotot) {
                    push(PF_ROTOT_LO, static_cast<float>(sp.rotot_lo));
                    push(PF_ROTOT_HI, static_cast<float>(sp.rotot_hi));
                }
            }
            // SRC: ffxEmitParticlePlus.cs:19 —— 到点就喷 count 颗
            for (const auto& ep : raw_emitparticles) {
                if (ep.tag.empty() || ep.count <= 0) continue;
                if (!tag_hit(d.tag, ep.tag)) continue;
                int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
                floor_time_info(ep.floor, ep.angle_offset, 0.0, t_ns, dur_ns, fl);
                d.p_bursts.push_back({static_cast<double>(t_ns) / 1e9, ep.count});
                if (EngineConfig::get().raw("HYPERORBIT_PARTDBG")) {
                    std::fprintf(stderr, "[Burst] tag='%.*s' t=%.3f count=%d\n", static_cast<int>(d.tag.size()), d.tag.data(),
                                 static_cast<double>(t_ns) / 1e9, static_cast<int>(ep.count));
                }
            }
            std::stable_sort(d.p_modes.begin(), d.p_modes.end(), [](const ParticleMode& a, const ParticleMode& b) { return a.t < b.t; });
            std::stable_sort(d.p_twens.begin(), d.p_twens.end(), [](const ParticleTween& a, const ParticleTween& b) { return a.t0 < b.t0; });
            std::stable_sort(d.p_bursts.begin(), d.p_bursts.end(), [](const ParticleBurst& a, const ParticleBurst& b) { return a.t < b.t; });
            if (d.p_auto) {
                d.p_start = 0.0f;
            } else {
                d.p_start = (first_start >= 0.0f) ? first_start : 1.0e9f;
            }
            // Stop 必须晚于 Start 才有意义
            d.p_stop = (stop > d.p_start) ? stop : 1.0e9f;
        }
    }

    out.bloom_events.reserve(raw_blooms.size());
    for (const auto& rb : raw_blooms) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rb.floor, rb.angle_offset, rb.duration_beats, t_ns, dur_ns, fl);
        // SRC: ffxBloomPlus.cs:58-59 —— `threshold = GetFloat("threshold") / 100f;`
        //                              `intensity = GetFloat("intensity") / 100f;`
        // 6.230：/100 **只在一处做**。求值端 `vfx.cpp:120-121` 已经做了 `bl.intensity/100`，
        //        这里再除一次会得到 222/10000 = 0.0222（< AddBloom 的 0.02 早退门限）⇒ bloom 整段静默。
        //        实测：双除后 86.563 与 NOBLOOM=1 完全逐像素相同（mean 25.4/25.4）⇒ bloom 贡献 0。
        //        故这里保持**百分比原值**透传。
        out.bloom_events.push_back({t_ns, dur_ns, static_cast<float>(rb.threshold), static_cast<float>(rb.intensity), rb.color, rb.enabled, rb.ease, {0, 0}});
    }
    if (!std::is_sorted(out.bloom_events.begin(), out.bloom_events.end(), cmp_t)) std::stable_sort(out.bloom_events.begin(), out.bloom_events.end(), cmp_t);
    dump_bloom_events(out);

    // HORB0033：SetFrameRate → 按时间排序（原版事件没有 duration，取 angleOffset 作为生效点）
    out.fps_events.reserve(raw_fps.size());
    for (const auto& rf : raw_fps) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rf.floor, rf.angle_offset, 0.0, t_ns, dur_ns, fl);
        out.fps_events.push_back({t_ns, rf.enabled, {0, 0, 0}, rf.fps});
    }
    std::stable_sort(out.fps_events.begin(), out.fps_events.end(),
                     [](const FpsEv& a, const FpsEv& b) { return a.t_ns < b.t_ns; });

    out.scale_planet_events.reserve(raw_scale_planets.size());
    for (const auto& rp : raw_scale_planets) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rp.floor, rp.angle_offset, rp.duration_beats, t_ns, dur_ns, fl);
        out.scale_planet_events.push_back({t_ns, dur_ns, static_cast<float>(rp.scale / 100.0), rp.target, rp.ease, {0, 0}});
    }
    if (!std::is_sorted(out.scale_planet_events.begin(), out.scale_planet_events.end(), cmp_t)) std::stable_sort(out.scale_planet_events.begin(), out.scale_planet_events.end(), cmp_t);

    out.scale_radius_events.reserve(raw_scale_radii.size());
    for (const auto& rr : raw_scale_radii) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rr.floor, 0.0, 0.0, t_ns, dur_ns, fl);
        out.scale_radius_events.push_back({t_ns, static_cast<float>(rr.scale / 100.0), 0});
    }
    if (!std::is_sorted(out.scale_radius_events.begin(), out.scale_radius_events.end(), cmp_t)) std::stable_sort(out.scale_radius_events.begin(), out.scale_radius_events.end(), cmp_t);

    out.move_track_events.reserve(raw_moves.size());
    for (const auto& rm : raw_moves) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rm.floor, rm.angle_offset, rm.duration_beats, t_ns, dur_ns, fl);
        int32_t s_fl = resolve_tile_ref(fl, rm.start_off, rm.start_rel);
        int32_t e_fl = resolve_tile_ref(fl, rm.end_off, rm.end_rel);
        if (s_fl > e_fl) std::swap(s_fl, e_fl);
        // 起算时刻 = **事件砖**（组件挂的那块砖）的 entryTime。
        // 真值：ffxPlusBase.cs:116-121 `startTime = component.entryTime + degreeOffset/180*crotchet`，
        //   component 是组件所挂的 floor；plusfx.csv 全量 dump 印证 att=35 → [34,34] st=12.9474（= entry(35)）。
        // 6.541 曾对 `(-1,'ThisTile')` 形状改成 entry(被移动砖)，方向反了（2758 条实例偏早一块砖），6.547 撤回。
        out.move_track_events.push_back({t_ns, dur_ns, s_fl, e_fl,
            static_cast<float>(rm.dx), static_cast<float>(rm.dy), static_cast<float>(rm.rot_deg),
            static_cast<float>(rm.scale / 100.0), static_cast<float>(rm.opacity / 100.0),
            rm.has_dx, rm.has_dy, rm.has_rot, rm.has_scale, rm.has_opacity, rm.ease,
            rm.has_scale_y, 0, rm.gap_length, static_cast<float>(rm.scale_y / 100.0)});
    }
    if (!std::is_sorted(out.move_track_events.begin(), out.move_track_events.end(), cmp_t)) std::stable_sort(out.move_track_events.begin(), out.move_track_events.end(), cmp_t);
    // HYPERORBIT_MTLIST=lo,hi：把解析后的 MoveTrack 逐条打出来（砖号区间过滤），
    //   用来查"某块砖到底被哪些事件动、这些事件是不是谱面里真有的"。
    if (const char* ml = std::getenv("HYPERORBIT_MTLIST")) {
        int lo = 0, hi = -1;
        std::sscanf(ml, "%d,%d", &lo, &hi);
        for (const auto& rep : raw_repeats) {
            std::fprintf(stderr, "[MTlist] REP floor=%d isFloor=%d cnt=%d fcount=%d interval=%.3f exec=%d tag=%s\n",
                         rep.floor, static_cast<int>(rep.is_floor), rep.repetitions, rep.floor_count,
                         rep.interval, static_cast<int>(rep.exec_cur), rep.tag.c_str());
        }
        for (const auto& mv : out.move_track_events) {
            if (mv.end_floor < lo || (hi >= 0 && mv.start_floor > hi)) continue;
            std::fprintf(stderr, "[MTlist] fl=[%d,%d] t=%.3f dur=%.3f d=(%.3f,%.3f) rot=%.2f sc=%.3f a=%.3f ease=%d gap=%d\n",
                         mv.start_floor, mv.end_floor, static_cast<double>(mv.t_ns) / 1e9,
                         static_cast<double>(mv.duration_ns) / 1e9,
                         static_cast<double>(mv.dx), static_cast<double>(mv.dy),
                         static_cast<double>(mv.rot_deg), static_cast<double>(mv.scale),
                         static_cast<double>(mv.opacity), static_cast<int>(mv.ease), mv.gap_length);
        }
    }

    out.recolor_track_events.reserve(raw_recolors.size());
    for (size_t rc_idx = 0; rc_idx < raw_recolors.size(); ++rc_idx) {
        const auto& rc = raw_recolors[rc_idx];
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rc.floor, rc.angle_offset, rc.duration_beats, t_ns, dur_ns, fl);
        int32_t s_fl = resolve_tile_ref(fl, rc.start_off, rc.start_rel);
        int32_t e_fl = resolve_tile_ref(fl, rc.end_off, rc.end_rel);
        if (s_fl > e_fl) std::swap(s_fl, e_fl);
        const uint8_t type_eff = rc.has_type ? rc.type : out.settings.track_color_type;
        const uint32_t c2v = rc.has_color2 ? rc.color2 : out.settings.sec_track_color;
        const uint8_t hc2 = (rc.has_color2 || type_eff == 1) ? 1 : 0;
        // 6.644：缺 color / 缺 trackColorType 的事件要**逐砖**取该砖当时的状态（见上面 rc_state 注释）。
        //   Stripes 的奇偶基准是 specialColorTypeStart（段起点）而不是事件起点，所以这种展开必须
        //   先按砖把该得的那一侧算成单色，再落成 Single —— 否则把 start_floor 改成砖号会把奇偶拍平。
        // 6.645：type≥2（Glow/Blink/Switch/Rainbow/Volume）同样必须逐砖展开 —— 原版 ColorFloor
        //   L1826-1849 对它们也是「写砖」：SetColor(white) + 直接赋 color1，**不入 TweenColor**
        //   （duration 参数被忽略），之后由 scrFloor.Update L1244-1288 用
        //   `Time.time + specialTimeOffset` 每帧重算。缺 color 时 color1 取 target.specialColor1
        //   ⇒ 颜色不变但**动画会起来**，所以这一类哪怕一个颜色都没给也要带 has_color=1，
        //   否则渲染端会当成"无事发生"、保留段色（旧行为，台账 6.644 的已知小差）。
        const bool per_tile = (!rc.has_color || !rc.has_type);
        if (per_tile) {
            const int32_t step = 1 + std::max(0, rc.gap_length);
            const int32_t lim = static_cast<int32_t>(n_tiles) - 1;
            for (int32_t k = s_fl; k <= e_fl && k <= lim; k += step) {
                TileColorState& st = rc_state[static_cast<size_t>(k)];
                uint32_t col = rc.has_color ? rc.color : st.c1;
                const uint32_t col2 = rc.has_color2 ? rc.color2 : st.c2;
                const uint8_t ty = rc.has_type ? rc.type : st.type;
                if (ty == 1) {
                    const bool c1_side = (((st.start - k) % 2) == 0);
                    col = c1_side ? col : col2;
                }
                const uint8_t sty = rc.has_style ? rc.style : st.style;
                // ColorFloor L1799-1805 是**无条件**整组覆盖 special*，缺键取砖上既有值 ⇒
                //   波形参数在两条分支之后都要落进 st（否则下一次缺键回落会拿到旧值）。
                const uint8_t pls = rc.has_pulse ? rc.pulse : st.pulse;
                const float ad = rc.has_anim_dur ? rc.anim_dur : st.anim_dur;
                const float pln = rc.has_pulse_len ? rc.pulse_len : st.pulse_len;
                st.pulse = pls;
                st.anim_dur = ad;
                st.pulse_len = pln;
                if (ty >= 2) {
                    out.recolor_track_events.push_back({t_ns, dur_ns, k, k, col, sty, 1, 1, rc.ease,
                                                        rc.glow, rc.has_glow, {0, 0, 0}, 0u, 0,
                                                        col2, 1u, ty, pls, {0, 0, 0}, ad, pln});
                    st.c1 = col;
                    st.c2 = col2;
                    st.type = ty;
                    st.style = sty;
                    // usedColorType=true ⇒ startOfColorChange = 事件起点；缺 type 时为
                    //   target.specialColorTypeStart（不动）。只有 Stripes 的奇偶会读它。
                    if (rc.has_type) st.start = s_fl;
                    continue;
                }
                // 只有事件真的给了颜色才改色：原版即使缺 color 也会拿 specialColor1/2 重放一次
                //   TweenColor，但目标 == 当前，视觉上等价于不改；这里直接 has_color=0，
                //   让渲染端保留砖的段色（否则会露出 tile.track_color 的未初始化哨兵）。
                const bool need_color = rc.has_color || rc.has_color2;
                if (need_color) {
                    out.recolor_track_events.push_back({t_ns, dur_ns, k, k, col, sty, 1, 1, rc.ease,
                                                        rc.glow, rc.has_glow, {0, 0, 0}, 0u, 0,
                                                        0xFFFFFFFFu, 0u, 0u});
                } else {
                    out.recolor_track_events.push_back({t_ns, dur_ns, k, k, 0xFFFFFFFFu, sty, 0, 1,
                                                        rc.ease, rc.glow, rc.has_glow, {0, 0, 0}, 0u, 0,
                                                        0xFFFFFFFFu, 0u, 0u});
                }
                st.c1 = col;
                st.c2 = col2;
                st.type = 0;   // 该砖此后是单色态
                st.style = sty;
                st.start = k;
            }
        } else {
            out.recolor_track_events.push_back({t_ns, dur_ns, s_fl, e_fl, rc.color, rc.style, rc.has_color, rc.has_style, rc.ease, rc.glow, rc.has_glow, {0, 0, 0}, rc_color_segs[rc_idx], rc.gap_length, c2v, hc2, type_eff});
            const int32_t step = 1 + std::max(0, rc.gap_length);
            const int32_t lim = static_cast<int32_t>(n_tiles) - 1;
            for (int32_t k = s_fl; k <= e_fl && k <= lim; k += step) {
                TileColorState& st = rc_state[static_cast<size_t>(k)];
                if (rc.has_color) st.c1 = rc.color;
                if (rc.has_color2) st.c2 = rc.color2;
                if (rc.has_type) st.type = rc.type;
                if (rc.has_style) st.style = rc.style;
                // ColorFloor L1799-1805 无条件覆盖整组 special*，缺键保持砖上旧值（6.645）
                if (rc.has_pulse) st.pulse = rc.pulse;
                if (rc.has_anim_dur) st.anim_dur = rc.anim_dur;
                if (rc.has_pulse_len) st.pulse_len = rc.pulse_len;
                if (rc.has_color || rc.has_type) st.start = s_fl;
            }
        }
    }
    if (!std::is_sorted(out.recolor_track_events.begin(), out.recolor_track_events.end(), cmp_t)) std::stable_sort(out.recolor_track_events.begin(), out.recolor_track_events.end(), cmp_t);

    out.filter_events.reserve(raw_filters.size());
    for (const auto& rf : raw_filters) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rf.floor, rf.angle_offset, rf.duration_beats, t_ns, dur_ns, fl);
        if (EngineConfig::get().fdbg)
            std::fprintf(stderr, "[rf] floor=%d t=%.3f id=%u en=%d fade=%g int=%g\n",
                         rf.floor, static_cast<double>(t_ns) / 1e9,
                         static_cast<unsigned>(rf.filter), static_cast<int>(rf.enabled),
                         static_cast<double>(rf.cp_fade), static_cast<double>(rf.intensity));
        // 6.157：V 的 250 ms 压缩已撤销。原版 crotchet 口径已核明：本段每拍 ≈0.0296 s
        //   （Mod floors.txt 的 bpm 列 10.12 × 基准 200 = 2024 BPM），我们的 beat_ns 0.03 与之对齐；
        //   用 64 拍 = 1.9 s 的 OutExpo 反算 90.0 的 Size = 77-27*(1-2^-1.19) = 61.8，
        //   与原版 DumpFx 实测 0.622 吻合（差 0.4%）⇒ 缓动本来就是对的，之前的"瞬时到位"是
        //   拿被 disableOthers 关掉/别的运行时刻的帧当基准造成的误判。
        FilterEvent fe{t_ns, dur_ns, static_cast<float>(rf.intensity), static_cast<uint8_t>(rf.filter), rf.enabled, rf.disable_others, rf.ease,
                                     static_cast<float>(rf.cp_radius), static_cast<float>(rf.cp_factor), rf.cp_fast, rf.cp_movie,
                                     static_cast<float>(rf.cp_aber), static_cast<float>(rf.cp_fade),
                                     static_cast<float>(rf.cp_zoomfade), static_cast<float>(rf.cp_zoomspeed),
                                     rf.cp_chroma,
                                     static_cast<float>(rf.cp_tvfade), static_cast<float>(rf.cp_tvadd),
                                     static_cast<float>(rf.cp_tvdist), rf.cp_tvnoise,
                                     static_cast<float>(rf.cp_glow_amount), static_cast<float>(rf.cp_glow_thr),
                                     static_cast<float>(rf.cp_glow_prec), static_cast<float>(rf.cp_glow_int),
                                     rf.cp_glow_rgb, rf.cp_glow, static_cast<float>(rf.cp_smooth),
                                     static_cast<float>(rf.cp_bright == -1e9 ? -9999.0 : rf.cp_bright),
                                     static_cast<float>(rf.cp_bleach == -1e9 ? -9999.0 : rf.cp_bleach),
                                     static_cast<float>(rf.cp_edge_gain == -1e9 ? -9999.0 : rf.cp_edge_gain),
                                     static_cast<float>(rf.cp_tvrgb_dist == -1e9 ? -9999.0 : rf.cp_tvrgb_dist),
                                     static_cast<float>(rf.cp_gb_bright == -1e9 ? -9999.0 : rf.cp_gb_bright),
                                     static_cast<float>(rf.cp_toon_thr == -1e9 ? -9999.0 : rf.cp_toon_thr),
                                     static_cast<float>(rf.cp_toon_dot == -1e9 ? -9999.0 : rf.cp_toon_dot),
                                     static_cast<float>(rf.cp_comics_dot == -1e9 ? -9999.0 : rf.cp_comics_dot),
                                     static_cast<float>(rf.cp_lines_s == -1e9 ? -9999.0 : rf.cp_lines_s),
                                     static_cast<float>(rf.cp_lines_p == -1e9 ? -9999.0 : rf.cp_lines_p),
                                     static_cast<float>(rf.cp_fxgrid_s == -1e9 ? -9999.0 : rf.cp_fxgrid_s),
                                     static_cast<float>(rf.cp_scan_size == -1e9 ? -9999.0 : rf.cp_scan_size),
                                     static_cast<float>(rf.cp_scan_speed == -1e9 ? -9999.0 : rf.cp_scan_speed),
                                     static_cast<float>(rf.cp_cthr == -1e9 ? -9999.0 : rf.cp_cthr),
                                     static_cast<float>(rf.cp_np_gamma == -1e9 ? -9999.0 : rf.cp_np_gamma),
                                     static_cast<float>(rf.cp_np_colors == -1e9 ? -9999.0 : rf.cp_np_colors),
                                     static_cast<float>(rf.cp_np_green == -1e9 ? -9999.0 : rf.cp_np_green),
                                      static_cast<float>(rf.fp_car_r), static_cast<float>(rf.fp_car_g),
                                      static_cast<float>(rf.fp_car_b), static_cast<float>(rf.fp_car_br),
                                      rf.fp_rgbcol,   // 6.433: Color_RGB
                                      static_cast<float>(rf.fp_dc_col == -1e9 ? 0.0 : rf.fp_dc_col / 100.0),   // 6.435：缺省 0 ⇒ 恒等（实测无 Alpha 时画面不改）
                                      static_cast<float>(rf.fp_yuv_y == -1e9 ? 0.0 : rf.fp_yuv_y / 100.0),
                                      static_cast<float>(rf.fp_yuv_u == -1e9 ? 0.0 : rf.fp_yuv_u / 100.0),
                                      static_cast<float>(rf.fp_yuv_v == -1e9 ? 0.0 : rf.fp_yuv_v / 100.0),
                                      static_cast<float>(rf.fp_hsv_h == -1e9 ? 180.0 : rf.fp_hsv_h / 100.0),
                                      static_cast<float>(rf.fp_hsv_s == -1e9 ? 1.0 : rf.fp_hsv_s / 100.0),
                                      static_cast<float>(rf.fp_hsv_v == -1e9 ? 1.0 : rf.fp_hsv_v / 100.0),
                                      // 6.438-6.440：public 字段缺席时 ADOFAI 会写 0（见 6.435 的 Alpha 现象），故缺省 0
                                      static_cast<float>(rf.fp_heat_dis == -1e9 ? 0.0 : rf.fp_heat_dis / 100.0),
                                      static_cast<float>(rf.fp_bf_size == -1e9 ? 0.0 : rf.fp_bf_size / 100.0),
                                      static_cast<float>(rf.fp_bf_dis == -1e9 ? 0.0 : rf.fp_bf_dis / 100.0),
                                      static_cast<float>(rf.fp_cp_gamma == -1e9 ? 0.0 : rf.fp_cp_gamma / 100.0),
                                      static_cast<float>(rf.fp_lens_cx == -1e9 ? 0.0 : rf.fp_lens_cx / 100.0),
                                      static_cast<float>(rf.fp_lens_cy == -1e9 ? 0.0 : rf.fp_lens_cy / 100.0),
                                      static_cast<float>(rf.fp_lens_dis == -1e9 ? 0.0 : rf.fp_lens_dis / 100.0),
                                      static_cast<float>(rf.fp_spot_r == -1e9 ? 0.0 : rf.fp_spot_r / 100.0),
                                      static_cast<float>(rf.fp_flush_value == -1e9 ? 0.0 : rf.fp_flush_value / 100.0),
                                      static_cast<float>(rf.fp_dotc_n == -1e9 ? 0.0 : rf.fp_dotc_n / 100.0),
                                      static_cast<float>(rf.fp_fly_dist == -1e9 ? 0.0 : rf.fp_fly_dist / 100.0),
                                      static_cast<float>(rf.fp_fly_fade == -1e9 ? 0.0 : rf.fp_fly_fade / 100.0),
                                      static_cast<float>(rf.fp_zebra_value == -1e9 ? 3.0 : rf.fp_zebra_value / 100.0),
                                     rf.advanced, rf.plane, 0,
                                     static_cast<float>(rf.cp_movx), static_cast<float>(rf.cp_movy),
                                     static_cast<float>(rf.fp_color > -1e8 ? rf.fp_color : 1.0),
                                     static_cast<float>(rf.fp_r0), static_cast<float>(rf.fp_r1),
                                     static_cast<float>(rf.fp_g0), static_cast<float>(rf.fp_g1),
                                     static_cast<float>(rf.fp_b0), static_cast<float>(rf.fp_b1),
                                     static_cast<float>(rf.fp_s0), static_cast<float>(rf.fp_s1),
                                     static_cast<float>(rf.fp_rot), static_cast<float>(rf.fp_posx), static_cast<float>(rf.fp_posy),
                                     static_cast<float>(rf.fp_amp_r == -1e9 ? 0.0 : rf.fp_amp_r / 100.0),
                                     static_cast<float>(rf.fp_amp_g == -1e9 ? 0.0 : rf.fp_amp_g / 100.0),
                                     static_cast<float>(rf.fp_amp_b == -1e9 ? 0.0 : rf.fp_amp_b / 100.0),
                                     static_cast<float>(rf.fp_sc_alpha == -1e9 ? 0.0 : rf.fp_sc_alpha / 100.0),
                                     static_cast<float>(rf.fp_eq_speed == -1e9 ? 0.0 : rf.fp_eq_speed / 100.0),
                                     static_cast<float>(rf.fp_eq_x == -1e9 ? 0.0 : rf.fp_eq_x / 100.0),
                                     static_cast<float>(rf.fp_eq_y == -1e9 ? 0.0 : rf.fp_eq_y / 100.0),
                                     static_cast<float>(rf.fp_diss),
                                     static_cast<float>(rf.fp_rr), static_cast<float>(rf.fp_rg), static_cast<float>(rf.fp_rb),
                                     static_cast<float>(rf.fp_gr), static_cast<float>(rf.fp_gg), static_cast<float>(rf.fp_gb),
                                     static_cast<float>(rf.fp_br), static_cast<float>(rf.fp_bg), static_cast<float>(rf.fp_bb),
                                     static_cast<float>(rf.fp_cr), static_cast<float>(rf.fp_cg), static_cast<float>(rf.fp_cb),
                                     static_cast<float>(rf.fp_sw), static_cast<float>(rf.fp_fd),
                                     0.0f,   // waves_time（预留未回填，占位对齐 FilterEvent 字段序）
                                     static_cast<float>(rf.fp_vig_size == -1e9 ? 0.55 : rf.fp_vig_size / 100.0),
                                     static_cast<float>(rf.fp_tun_val == -1e9 ? 0.60 : rf.fp_tun_val / 100.0),
                                     static_cast<float>(rf.fp_tun_val2 == -1e9 ? 0.40 : rf.fp_tun_val2 / 100.0),
                                     static_cast<float>(rf.fp_tun_int == -1e9 ? 1.00 : rf.fp_tun_int / 100.0)};
        for (int k = 0; k < 8; ++k) fe.gp[k] = rf.gp[k];
        fe.gcol[0] = rf.gcol[0]; fe.gcol[1] = rf.gcol[1];
        fe.gp_mask = rf.gp_mask; fe.gcol_mask = rf.gcol_mask;
        // 6.533：mask + 显式标志（vfx.cpp 一律读这里，不再看参数位的负哨兵）
        fe.has_fade = static_cast<uint8_t>((rf.pf_mask & 1u) ? 1 : 0);
        fe.has_zoomfade = static_cast<uint8_t>((rf.pf_mask & 2u) ? 1 : 0);
        fe.has_zoomspeed = static_cast<uint8_t>((rf.pf_mask & 4u) ? 1 : 0);
        fe.has_aber = static_cast<uint8_t>((rf.pf_mask & 8u) ? 1 : 0);
        fe.cp_hole = rf.cp_hole;
        fe.cp_vintage = rf.cp_vintage;
        fe.cp_fly_zoom = static_cast<float>(rf.fp_fly_zoom == -1e9 ? 0.0 : rf.fp_fly_zoom / 100.0);
        if (rf.target_type == 1) {
            out.deco_filter_events.push_back({rf.deco_tag, fe});
        } else {
            if (rf.plane == 0) out.has_bg_filters = true;
            out.filter_events.push_back(fe);
        }
    }
    if (!std::is_sorted(out.filter_events.begin(), out.filter_events.end(), cmp_t)) std::stable_sort(out.filter_events.begin(), out.filter_events.end(), cmp_t);
    std::stable_sort(out.deco_filter_events.begin(), out.deco_filter_events.end(),
                     [](const Chart::DecoFilterEvent& a, const Chart::DecoFilterEvent& b) { return a.ev.t_ns < b.ev.t_ns; });

    out.screen_tile_events.reserve(raw_screen_tiles.size());
    for (const auto& rs : raw_screen_tiles) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rs.floor, rs.angle_offset, rs.duration_beats, t_ns, dur_ns, fl);
        out.screen_tile_events.push_back({t_ns, dur_ns, static_cast<float>(rs.tile_x), static_cast<float>(rs.tile_y), rs.ease, {0, 0, 0}});
    }
    if (!std::is_sorted(out.screen_tile_events.begin(), out.screen_tile_events.end(), cmp_t)) std::stable_sort(out.screen_tile_events.begin(), out.screen_tile_events.end(), cmp_t);

    out.hall_of_mirrors_events.reserve(raw_halls.size());
    for (const auto& rh : raw_halls) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rh.floor, rh.angle_offset, 0.0, t_ns, dur_ns, fl);
        out.hall_of_mirrors_events.push_back({t_ns, rh.enabled, {0, 0, 0, 0, 0, 0, 0}});
    }
    if (!std::is_sorted(out.hall_of_mirrors_events.begin(), out.hall_of_mirrors_events.end(), cmp_t)) std::stable_sort(out.hall_of_mirrors_events.begin(), out.hall_of_mirrors_events.end(), cmp_t);

    out.move_deco_events.reserve(raw_move_decos.size());
    for (const auto& md : raw_move_decos) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(md.floor, md.angle_offset, md.duration_beats, t_ns, dur_ns, fl);
        if (EngineConfig::get().decodbg && (md.mask & (1u << 13))) {
            const char* nm = (md.image_id >= 0 && static_cast<size_t>(md.image_id) < out.image_names.size())
                                 ? out.image_names[static_cast<size_t>(md.image_id)].c_str() : "(none)";
            std::fprintf(stderr, "[MvImg] floor=%d tag='%s' image_id=%d '%s'\n",
                         md.floor, md.tag.c_str(), md.image_id, nm);
        }
        out.move_deco_events.push_back({
            t_ns, dur_ns, md.tag, md.image_id,
            static_cast<float>(md.px), static_cast<float>(md.py), static_cast<float>(md.rot_deg),
            static_cast<float>(md.sx), static_cast<float>(md.sy), static_cast<float>(md.opacity),
            static_cast<float>(md.par_x), static_cast<float>(md.par_y),
            static_cast<float>(md.par_ox), static_cast<float>(md.par_oy),
            md.color, md.depth, md.visible, md.ease, md.mask,
            static_cast<float>(md.piv_x), static_cast<float>(md.piv_y),
            static_cast<float>(md.crop_piv_x / (100.0 * std::max(0.1f, out.settings.tile_size))),
            static_cast<float>(md.crop_piv_y / (100.0 * std::max(0.1f, out.settings.tile_size))),
            static_cast<float>(md.orig_w), static_cast<float>(md.orig_h),
            md.rel_to,
            md.masking_type, md.use_mask_depth, md.mask_front_depth, md.mask_back_depth, md.mask_target_tag,
            md.image_smoothing
        });
    }
    if (!std::is_sorted(out.move_deco_events.begin(), out.move_deco_events.end(), cmp_t)) std::stable_sort(out.move_deco_events.begin(), out.move_deco_events.end(), cmp_t);

    // 调试：HYPERORBIT_MDDBG=1 打印前 12 秒的 MoveDecorations（tag/时间/可见性/透明度）
    if (EngineConfig::get().has("HYPERORBIT_MDDBG")) {
        std::fprintf(stderr, "[MD] floor1 t_ns=%.3f beat_ns=%.1f bpm=%.1f raw=%zu events=%zu\n",
                     static_cast<double>(out.tiles.empty() ? 0 : out.tiles[1].t_ns) * 1e-9,
                     (out.tiles.empty() ? 0.0 : 60.0 / std::abs(out.tiles[1].bpm)) * 1e9,
                     out.tiles.empty() ? 0.0 : std::abs(out.tiles[1].bpm),
                     raw_move_decos.size(), out.move_deco_events.size());
        int shown = 0;
        for (const auto& me : out.move_deco_events) {
            if (me.t_ns > static_cast<int64_t>(22e9)) break;
            if (shown++ >= 40) break;
            std::fprintf(stderr, "[MD] t=%.3f tag='%s' dur=%.3f vis=%d op=%.2f mask=0x%X\n",
                         static_cast<double>(me.t_ns) * 1e-9, me.tag.c_str(),
                         static_cast<double>(me.duration_ns) * 1e-9,
                         static_cast<int>(me.visible), static_cast<double>(me.opacity), me.mask);
        }
        for (const auto& md : raw_move_decos) {
            if (md.floor != 3) continue;
            int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
            floor_time_info(md.floor, md.angle_offset, md.duration_beats, t_ns, dur_ns, fl);
            std::fprintf(stderr, "[MD3] raw floor=3 tag='%s' t=%.3f vis=%d op=%.2f mask=0x%X img=%d\n",
                         md.tag.c_str(), static_cast<double>(t_ns) * 1e-9,
                         static_cast<int>(md.visible), static_cast<double>(md.opacity), md.mask, md.image_id);
        }
        for (int k = 0; k < 80 && k < static_cast<int>(out.tiles.size()); ++k) {
            std::fprintf(stderr, "[Tile] k=%d t=%.3f bpm=%.2f ang=%.1f dt=%.3f\n", k,
                         static_cast<double>(out.tiles[k].t_ns) * 1e-9,
                         out.tiles[k].bpm, out.tiles[k].angle_deg,
                         static_cast<double>(out.tiles[k].dt_ns) * 1e-9);
        }
    }
    // ---------- Hide.hideJudgment：按砖升序去重 ----------
    out.hide_judge_floors.reserve(hides.size());
    for (const auto& hd : hides) {
        if (hd.hide_judgment) out.hide_judge_floors.push_back(hd.floor);
    }
    std::sort(out.hide_judge_floors.begin(), out.hide_judge_floors.end());
    out.hide_judge_floors.erase(std::unique(out.hide_judge_floors.begin(), out.hide_judge_floors.end()),
                                out.hide_judge_floors.end());

    // ---------- 2.9 新事件：原始记录 → 运行时结构（HORB0023） ----------
    out.scroll_events.reserve(raw_scrolls.size());
    for (const auto& rs : raw_scrolls) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rs.floor, rs.angle_offset, 0.0, t_ns, dur_ns, fl);
        out.scroll_events.push_back({t_ns,
                                     static_cast<float>(rs.sx / 100.0),
                                     static_cast<float>(rs.sy / 100.0)});
    }
    if (!std::is_sorted(out.scroll_events.begin(), out.scroll_events.end(), cmp_t)) std::stable_sort(out.scroll_events.begin(), out.scroll_events.end(), cmp_t);

    // HORB0077：SetPlanetRotation / ScaleMargin 不走独立事件表 —— 它们在砖循环里已落成
    // Tile::planet_ease / Tile::margin_scale（与原版 scrFloor 字段一一对应）。

    out.cond_events.reserve(raw_conds.size());
    for (const auto& rc : raw_conds) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rc.floor, rc.angle_offset, 0.0, t_ns, dur_ns, fl);
        ConditionalEv ce{};
        ce.t_ns = t_ns; ce.floor = fl;
        ce.perfect = rc.perfect;
        // 原版：earlyPerfectTag 为空时回退 hitTag，veryEarly 回退 barelyTag…
        auto pick = [](const std::string& a, const std::string& b) { return a.empty() ? b : a; };
        ce.early = rc.early; ce.late = rc.late;
        ce.very_early = rc.very_early; ce.very_late = rc.very_late;
        ce.too_early = rc.too_early; ce.too_late = pick(rc.too_late, rc.miss);
        ce.loss = rc.loss;
        out.cond_events.push_back(std::move(ce));
    }
    if (!std::is_sorted(out.cond_events.begin(), out.cond_events.end(), cmp_t)) std::stable_sort(out.cond_events.begin(), out.cond_events.end(), cmp_t);

    out.input_events.reserve(raw_inputs.size());
    for (const auto& ri : raw_inputs) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(ri.floor, ri.angle_offset, 0.0, t_ns, dur_ns, fl);
        out.input_events.push_back({t_ns, fl, ri.target, ri.state,
                                static_cast<uint8_t>(ri.ignore_input ? 1 : 0), 0, ri.tag});
    }
    if (!std::is_sorted(out.input_events.begin(), out.input_events.end(), cmp_t)) std::stable_sort(out.input_events.begin(), out.input_events.end(), cmp_t);

    out.hitsound_events.reserve(raw_sounds.size());
    out.play_sound_events.reserve(raw_sounds.size());
    for (const auto& rs : raw_sounds) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rs.floor, rs.angle_offset, rs.duration_beats, t_ns, dur_ns, fl);
        if (rs.is_hold) {
            HitsoundEv he{};
            he.t_ns = t_ns; he.floor = fl;
            he.hitsound = static_cast<int16_t>(hit_sound_index(rs.hitsound));
            he.volume = rs.volume;
            he.hold_len = static_cast<float>(rs.duration_beats);
            out.hitsound_events.push_back(he);
        } else {
            // SetHitsound 与 PlaySound 都写同一个列表；is_play_sound 区分一次性 PlaySound 与 SetHitsound
            HitsoundEv he{};
            he.t_ns = t_ns; he.floor = fl;
            he.hitsound = static_cast<int16_t>(hit_sound_index(rs.hitsound));
            he.game_sound = static_cast<int16_t>(rs.game_sound);
            he.volume = rs.volume;
            if (rs.is_play_sound) he.hold_len = -2.0f;   // -2 = 一次性 PlaySound
            out.hitsound_events.push_back(he);
            if (rs.is_play_sound) {
                PlaySoundEv pe{};
                pe.t_ns = t_ns;
                pe.key = rs.hitsound;
                pe.hitsound = static_cast<int16_t>(hit_sound_index(rs.hitsound));
                pe.volume = rs.volume;
                pe.pitch = rs.pitch;
                // SRC: ffxPlaySound.cs:63/83 —— `offset`(ms) 让排程提前、内置采样再跳过开头
                pe.offset_ns = static_cast<int64_t>(std::llround(rs.offset_ms * 1e6));
                pe.dur_ns = static_cast<int64_t>(rs.dur_ms * 1e6);
                out.play_sound_events.push_back(std::move(pe));
            }
        }
        if (!rs.event_tag.empty()) {
            TaggedAction ta{}; ta.tag = rs.event_tag; ta.kind = TFX_SOUND;
            ta.f[0] = rs.volume; ta.a = static_cast<int32_t>(hit_sound_index(rs.hitsound));
            out.tagged_actions.push_back(std::move(ta));
        }
    }
    if (!std::is_sorted(out.hitsound_events.begin(), out.hitsound_events.end(), cmp_t)) std::stable_sort(out.hitsound_events.begin(), out.hitsound_events.end(), cmp_t);
    if (!std::is_sorted(out.play_sound_events.begin(), out.play_sound_events.end(), cmp_t)) std::stable_sort(out.play_sound_events.begin(), out.play_sound_events.end(), cmp_t);

    out.holdsound_events.reserve(raw_holdsounds.size());
    for (const auto& rhs : raw_holdsounds) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rhs.floor, rhs.angle_offset, 0.0, t_ns, dur_ns, fl);
        HoldSoundEv ev{};
        ev.t_ns = t_ns;
        ev.floor = fl;
        ev.start_sound = rhs.start_sound;
        ev.loop_sound = rhs.loop_sound;
        ev.end_sound = rhs.end_sound;
        ev.mid_sound = rhs.mid_sound;
        ev.mid_type = rhs.mid_type;
        ev.mid_rel = rhs.mid_rel;
        ev.mid_delay_beats = rhs.mid_delay_beats;
        ev.volume = rhs.volume;
        out.holdsound_events.push_back(ev);
    }
    if (!std::is_sorted(out.holdsound_events.begin(), out.holdsound_events.end(), cmp_t)) {
        std::stable_sort(out.holdsound_events.begin(), out.holdsound_events.end(), cmp_t);
    }

    // Multitap / TileDimensions / 图标 / Checkpoint
    out.taps.reserve(raw_taps.size());
    for (const auto& rt : raw_taps) out.taps.push_back({rt.floor, static_cast<uint8_t>(std::clamp(rt.taps, 1, 99)), {0, 0, 0}});
    std::sort(out.taps.begin(), out.taps.end(), cmp_floor);

    if (!raw_dims.empty()) {
        if (!std::is_sorted(raw_dims.begin(), raw_dims.end(), cmp_floor)) std::stable_sort(raw_dims.begin(), raw_dims.end(), cmp_floor);
        for (size_t i = 0; i < raw_dims.size(); ++i) {
            DimSeg s{};
            s.first = raw_dims[i].floor;
            s.last = (i + 1 < raw_dims.size()) ? (raw_dims[i + 1].floor - 1) : static_cast<int32_t>(N);
            s.len = static_cast<float>(std::max(0.0, raw_dims[i].len / 100.0));
            s.wid = static_cast<float>(std::max(0.0, raw_dims[i].wid / 100.0));
            out.dim_segs.push_back(s);
        }
    }

    out.floor_icons.reserve(raw_icons.size());
    for (const auto& ri : raw_icons) {
        out.floor_icons.push_back({ri.floor, ri.icon, ri.flip, ri.gray, 0, ri.angle});
    }
    if (!std::is_sorted(out.floor_icons.begin(), out.floor_icons.end(), cmp_floor)) std::stable_sort(out.floor_icons.begin(), out.floor_icons.end(), cmp_floor);

    out.checkpoints.reserve(raw_checks.size());
    for (const auto& rch : raw_checks) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rch.floor, rch.ao, 0.0, t_ns, dur_ns, fl);
        out.checkpoints.push_back({t_ns, fl, rch.off});
    }
    if (!std::is_sorted(out.checkpoints.begin(), out.checkpoints.end(), cmp_t)) std::stable_sort(out.checkpoints.begin(), out.checkpoints.end(), cmp_t);

    out.hud_text_events.reserve(raw_hudtexts.size());
    for (const auto& rh : raw_hudtexts) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rh.floor, rh.angle_offset, rh.duration_beats, t_ns, dur_ns, fl);
        HudTextEv he{};
        he.t_ns = t_ns; he.dur_ns = dur_ns; he.ease = rh.ease;
        he.title = rh.title; he.title_color = rh.color;
        he.has_title = rh.has_title; he.has_color = rh.has_color; he.has_pos = rh.has_pos;
        he.pos_x = static_cast<float>(rh.px); he.pos_y = static_cast<float>(rh.py);
        he.shadow_color = rh.shadow; he.has_shadow = rh.has_shadow;
        he.congrats_text = rh.congrats_text; he.perfect_text = rh.perfect_text;
        out.hud_text_events.push_back(std::move(he));
    }
    if (!std::is_sorted(out.hud_text_events.begin(), out.hud_text_events.end(), cmp_t)) std::stable_sort(out.hud_text_events.begin(), out.hud_text_events.end(), cmp_t);

    out.set_text_events.reserve(raw_set_texts.size());
    for (const auto& rs : raw_set_texts) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rs.floor, rs.angle_offset, 0.0, t_ns, dur_ns, fl);
        out.set_text_events.push_back({t_ns, rs.tag, rs.text});
    }
    if (!std::is_sorted(out.set_text_events.begin(), out.set_text_events.end(), cmp_t)) std::stable_sort(out.set_text_events.begin(), out.set_text_events.end(), cmp_t);

    out.set_object_events.reserve(raw_set_objects.size());
    for (const auto& rs : raw_set_objects) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        // SRC: ffxSetObjectPlus.cs:241 `duration = evnt.GetFloat("duration") * crotchet`
        floor_time_info(rs.floor, rs.angle_offset, rs.duration_beats, t_ns, dur_ns, fl);
        SetObjectEv e = rs.ev;
        e.t_ns = t_ns; e.dur_ns = dur_ns;
        out.set_object_events.push_back(std::move(e));
    }
    if (!std::is_sorted(out.set_object_events.begin(), out.set_object_events.end(), cmp_t)) std::stable_sort(out.set_object_events.begin(), out.set_object_events.end(), cmp_t);

    // 带 eventTag 的视觉事件 → 可被 SetConditionalEvents / SetInputEvent 手动重放的动作
    auto add_tag = [&](const std::string& tag) -> bool { return !tag.empty(); };
    for (const auto& rf : raw_flashes) {
        if (!add_tag(rf.event_tag)) continue;
        TaggedAction ta{}; ta.tag = rf.event_tag; ta.kind = TFX_FLASH; ta.ease = rf.ease;
        ta.dur_ns = dur_from_beats(rf.floor, rf.duration_beats);
        ta.color = rf.start_color;
        ta.a = static_cast<int32_t>(rf.end_color);              // 终点色（原样塞进 int32）
        ta.f[0] = static_cast<float>(rf.start_opacity / 100.0);
        ta.f[1] = static_cast<float>(rf.end_opacity / 100.0);
        ta.i[0] = rf.plane;
        out.tagged_actions.push_back(std::move(ta));
    }
    for (const auto& rsh : raw_shakes) {
        if (!add_tag(rsh.event_tag)) continue;
        TaggedAction ta{}; ta.tag = rsh.event_tag; ta.kind = TFX_SHAKE; ta.ease = rsh.ease;
        ta.dur_ns = dur_from_beats(rsh.floor, rsh.duration_beats);
        ta.f[0] = static_cast<float>(rsh.strength); ta.f[1] = static_cast<float>(rsh.intensity);
        ta.i[0] = rsh.fade_out;
        out.tagged_actions.push_back(std::move(ta));
    }
    for (const auto& rb : raw_blooms) {
        if (!add_tag(rb.event_tag)) continue;
        TaggedAction ta{}; ta.tag = rb.event_tag; ta.kind = TFX_BLOOM; ta.ease = rb.ease;
        ta.dur_ns = dur_from_beats(rb.floor, rb.duration_beats);
        ta.f[0] = static_cast<float>(rb.threshold); ta.f[1] = static_cast<float>(rb.intensity);
        ta.i[0] = rb.enabled; ta.color = rb.color;
        out.tagged_actions.push_back(std::move(ta));
    }
    for (const auto& rf : raw_filters) {
        if (!add_tag(rf.event_tag)) continue;
        TaggedAction ta{}; ta.tag = rf.event_tag; ta.kind = TFX_FILTER; ta.ease = rf.ease;
        ta.dur_ns = dur_from_beats(rf.floor, rf.duration_beats);
        ta.f[0] = static_cast<float>(rf.intensity);
        ta.i[0] = static_cast<uint8_t>(rf.filter); ta.i[1] = rf.enabled; ta.i[2] = rf.disable_others;
        out.tagged_actions.push_back(std::move(ta));
    }
    for (const auto& rm : raw_moves) {
        if (!add_tag(rm.event_tag)) continue;
        TaggedAction ta{}; ta.tag = rm.event_tag; ta.kind = TFX_MOVETRACK; ta.ease = rm.ease;
        ta.dur_ns = dur_from_beats(rm.floor, rm.duration_beats);
        ta.a = resolve_tile_ref(rm.floor, rm.start_off, rm.start_rel);
        ta.b = resolve_tile_ref(rm.floor, rm.end_off, rm.end_rel);
        ta.f[0] = static_cast<float>(rm.dx); ta.f[1] = static_cast<float>(rm.dy);
        ta.f[2] = static_cast<float>(rm.rot_deg); ta.f[3] = static_cast<float>(rm.scale / 100.0);
        ta.f[4] = static_cast<float>(rm.opacity / 100.0);
        ta.f[5] = static_cast<float>(rm.scale_y / 100.0);
        ta.i[0] = rm.has_dx; ta.i[1] = rm.has_dy; ta.i[2] = rm.has_rot;
        ta.i[3] = rm.has_scale; ta.i[4] = rm.has_opacity; ta.i[5] = rm.has_scale_y;
        ta.gap_length = rm.gap_length;
        out.tagged_actions.push_back(std::move(ta));
    }
    for (const auto& rc : raw_recolors) {
        if (!add_tag(rc.event_tag)) continue;
        TaggedAction ta{}; ta.tag = rc.event_tag; ta.kind = TFX_RECOLOR; ta.ease = rc.ease;
        ta.dur_ns = dur_from_beats(rc.floor, rc.duration_beats);
        ta.a = resolve_tile_ref(rc.floor, rc.start_off, rc.start_rel);
        ta.b = resolve_tile_ref(rc.floor, rc.end_off, rc.end_rel);
        ta.color = rc.color;
        ta.i[0] = rc.has_color; ta.i[1] = rc.has_style; ta.i[2] = rc.style;
        out.tagged_actions.push_back(std::move(ta));
    }
    for (const auto& rc : raw_cams) {
        if (!add_tag(rc.event_tag)) continue;
        TaggedAction ta{}; ta.tag = rc.event_tag; ta.kind = TFX_CAMERA; ta.ease = rc.ease;
        ta.dur_ns = dur_from_beats(rc.floor, rc.duration_beats);
        ta.f[0] = static_cast<float>(rc.pos_x); ta.f[1] = static_cast<float>(rc.pos_y);
        ta.f[2] = static_cast<float>(rc.rot); ta.f[3] = static_cast<float>(rc.zoom);
        ta.i[0] = rc.has_pos; ta.i[1] = rc.has_rot; ta.i[2] = rc.has_zoom; ta.i[3] = static_cast<uint8_t>(rc.rel);
        out.tagged_actions.push_back(std::move(ta));
    }
    for (const auto& rb : raw_bgs) {
        if (rb.event_tag.empty()) continue;
        TaggedAction ta{}; ta.tag = rb.event_tag; ta.kind = TFX_BGCOLOR; ta.color = rb.color; ta.i[0] = (rb.image_id >= 0) ? 1 : 0;
        out.tagged_actions.push_back(std::move(ta));
    }
    for (const auto& rh : raw_halls) {
        if (rh.event_tag.empty()) continue;
        TaggedAction ta{}; ta.tag = rh.event_tag; ta.kind = TFX_HALL; ta.i[0] = rh.enabled;
        out.tagged_actions.push_back(std::move(ta));
    }
    for (const auto& rs : raw_scrolls) {
        if (rs.event_tag.empty()) continue;
        TaggedAction ta{}; ta.tag = rs.event_tag; ta.kind = TFX_SCROLL;
        ta.f[0] = static_cast<float>(rs.sx / 100.0); ta.f[1] = static_cast<float>(rs.sy / 100.0);
        out.tagged_actions.push_back(std::move(ta));
    }
    for (const auto& rst : raw_screen_tiles) {
        if (rst.event_tag.empty()) continue;
        TaggedAction ta{}; ta.tag = rst.event_tag; ta.kind = TFX_SCREENTILE; ta.ease = rst.ease;
        ta.dur_ns = dur_from_beats(rst.floor, rst.duration_beats);
        ta.f[0] = static_cast<float>(rst.tile_x); ta.f[1] = static_cast<float>(rst.tile_y);
        out.tagged_actions.push_back(std::move(ta));
    }
    for (const auto& rsp : raw_scale_planets) {
        if (rsp.event_tag.empty()) continue;
        TaggedAction ta{}; ta.tag = rsp.event_tag; ta.kind = TFX_SCALE_PLANETS; ta.ease = rsp.ease;
        ta.dur_ns = dur_from_beats(rsp.floor, rsp.duration_beats);
        ta.f[0] = static_cast<float>(rsp.scale / 100.0); ta.i[0] = rsp.target;
        out.tagged_actions.push_back(std::move(ta));
    }
    {
        std::stable_sort(out.tagged_actions.begin(), out.tagged_actions.end(),
                         [](const TaggedAction& a, const TaggedAction& b) { return a.tag < b.tag; });
    }

    auto t_end = std::chrono::high_resolution_clock::now();
    out.parse_ms = std::chrono::duration<double, std::milli>(t_end - t_start).count();
    load_log("JSON 解析 + 摆砖完成: %llu 砖, %.2f s 时长, 用时 %.0f ms",
             static_cast<unsigned long long>(out.tiles.size()),
             static_cast<double>(out.total_duration_ns) / 1e9, out.parse_ms);

    {
        const auto t_blk = std::chrono::steady_clock::now();
        build_tile_blocks(out);
        load_log("砖块分块索引: %zu 块, 用时 %.0f ms", out.tile_blocks.size(),
                 std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t_blk).count());
    }
    load_uv2off_sidecar(adofai_path, out);   // 6.483
    dump_tile_times(out);
    return true;
}










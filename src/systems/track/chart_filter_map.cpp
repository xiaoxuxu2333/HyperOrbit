// systems/track/chart_filter_map.cpp — 滤镜名 → FilterType 的唯一映射（6.665 从 chart.cpp 搬出）
//
//   353 行 if 链，顺序本身就是语义：长前缀先判，宽泛子串（Blur / Grain / Noise / Vision）
//   必须排在具体分支之后，否则会被整支吃掉。改顺序前先看注释里记的台账编号。
#include "systems/track/chart_internal.h"

#include <string_view>

FilterType parse_filter_type(std::string_view s) {
    auto has = [&](std::string_view sub) { return s.find(sub) != std::string_view::npos; };
    // TV 雪花在下面 Grain 的 has("Noise") 之前判掉，否则 Noise_TV_3 会被当成普通颗粒
    // 6.394：只认 *_3 这一支 —— 我方 NoiseTV3 的 shader 真值就是 CameraFilterPack_Noise_TV_3。
    //   此前 has("Noise_TV") 把 Noise_TV / Noise_TV_2 / TV_Noise 三支不同 shader 一并吞掉。
    if (has("Noise_TV_3") || has("Noise_TV3") || has("Noise_TV_2") || has("Noise_TV2")) return FilterType::NoiseTV3;
    // 6.394：这几个是各自独立的 shader，我方尚未实现 ⇒ 显式落 None，不再借 Grain / NoiseTV3 顶替。
    //   必须排在 Static / Grain 两行之前（那两行的 has("Noise") 会把它们吃掉）。
    //   ⚠ Color_Noise 故意不在此列：SUPERMIX floor=3 起它一直 enabled，摘掉会让 t=268 掉出 quick 基线
    //   （实测 MAE 0.0402 / max 4 / 233356 字节）。待 Color_Noise 的 shader 真值到手后单独实现再摘。
    if (has("TV_Noise") && !has("Noise_TV")) return FilterType::TVNoise;
    // 6.758：高级 Noise_TV（CameraFilterPack_Noise_TV，无后缀）独立走 FilterType::NoiseTV
    if (has("Noise_TV")) return FilterType::NoiseTV;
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
    if (has("Distortion_ShockWave")) return FilterType::DistortionShockWave;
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
    if (has("Pixelisation_OilPaint")) return FilterType::PixelisationOilPaint;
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
    if (has("FX_Hexagon_Black")) return FilterType::HexagonBlack;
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
    // 6.753：Legacy PixelSnow 走 CameraFilterPackLegacy_Atmosphere_Snow_8bits，不能落入下面的 Pixelate
    if (has("PixelSnow")) return FilterType::AtmosphereSnow8bits;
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
    if (s == "PetalsInstant") return FilterType::PetalsInstant;
    if (s == "Petals") return FilterType::Petals;
    return FilterType::None;
}

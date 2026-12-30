// systems/track/chart.h — Chart 数据结构真源（砖/事件段/装饰/文字）+ 加载接口。
#pragma once

#include <cstdint>
#include <algorithm>
#include <string>
#include <utility>
#include <vector>
#include "easing.h"

enum class CamRelativeTo : uint8_t {
    Unset = 0,
    Player = 1,
    Tile = 2,
    Global = 3,
    LastPosition = 4,
    LastPositionNoRotation = 5,
};

enum class TrackStyle : uint8_t {
    Standard = 0,
    Neon = 1,
    NeonLight = 2,
    Basic = 3,
    Gems = 4,     // 与 ADOFAI TrackStyle 顺序一致（Basic, Gems, Minimal）
    Minimal = 5,
};

enum class FilterType : uint8_t {
    None = 0,
    Grayscale,
    Sepia,
    Invert,
    Contrast,
    Posterize,
    Aberration,
    Blur,
    VHS,
    Glitch,
    Fisheye,
    Waves,
    Pixelate,
    Grain,
    ColorNoise,   // 6.402：CameraFilterPack_Color_Noise（colornoise_01.asm）
                  //   n = frac(sin(dot(uv,(12.9898,78.233)))*43758.546875)；out = lerp(src, n, _Noise)
                  //   噪点是**静态**的（_TimeX 传了但 ps 不读），且为灰度单值
    BlurDither2x2, // 6.403：CameraFilterPack_Blur_Dithering2x2（dith_01.asm）
                  //   Level 次采样沿 Distance 方向从 uv-step/2 到 uv+step/2，
                  //   起点加 dither*(step/(Level-1))，dither ∈ {0.75, 0}（2×2 模式）
    BlurNoise,     // 6.404：CameraFilterPack_Blur_Noise（bnoise_01.asm）
                  //   同族 4-tap，但起点是 base + n*inc，n = frac(sin(dot(uv + frac(TimeX), K))*43758.55) - 0.5
    TVArtefact,    // 6.405：CameraFilterPack_TV_Artefact（arto_01.asm）
                   //   T = round(TimeX*12)；用 T 的哈希噪声做 RGB 通道横向错位 + 色彩偏移，
    TVChromatical, // 6.406：CameraFilterPack_TV_Chromatical（chroma_01.asm）
                   //   _TimeX += dt*2（初值 0，>100 归 0）；cb0[2] = (_TimeX, Fade, Intensity, Speed)
    TVDistorted,   // 6.407：CameraFilterPack_TV_Distorted（tvd_01.asm）
                   //   d = Distortion*(0.004*h1*cos(25*T*y/35) + 0.003*hz*cos(80*T*y/35))
    TVNoise,      // 6.413：CameraFilterPack_TV_Noise（tvn_01.asm）
                  //   q = round(T*20)；h = frac(cos(dot((q, qRoundY/1280... ))) * 43758.546875)
                  //   out.rgb = tex*(1 - h*Fade), out.a = lerp(a, 1, h*Fade)
    DistortionDream2, // 6.412：CameraFilterPack_Distortion_Dream2（dd2_01.asm）
                      //   su = u*Speed + D*T, sv = v*Speed + D*T
                      //   a = 1+0.5cos(su), b = 1+0.5sin(sv)
                      //   out = ((u + 0.02*(a+cos b))*0.9, (v + 0.02*(sin a + b))*0.9)
    DistortionFlag, // 6.411：CameraFilterPack_Distortion_Flag（df_01.asm）
                    //   out = ((D*dx + u+T + 0.11)*0.79, (D*dy + v+T + 0.11)*0.79)，T=_TimeX
                    //   dx = 0.0266c4 + 0.003c8 + 0.0025c40（c 均为 cos((v+T)*k)）
                    //   dy = 0.01*cos((u+T)*10) + 0.05*cos((v+T)*5) + 0.004*cos((u+T)*30)
    TVVhs,        // 6.410：CameraFilterPack_TV_VHS（vhs_01.asm）
                   //   T=_TimeX；水平抖动 (h2-0.5)/Cryptage；竖直 = 1-(frac(T*Calibrage+1-v)+(h3-0.5)/Parasite)
                   //   采样后再按行哈希判定，落在条带内加 ±0.5*0.1 噪声，否则整体 +WhiteParasite
    DistortionDream, // 6.409：CameraFilterPack_Distortion_Dream（cd_01.asm）
                   //   t = TimeX*0.75；uv1 = (cos t, sin t) + uv)*D*0.15 → a = tex(uv1)
                   //   out = tex((a.r*D*0.05 + uv.x, uv.y))；D = filter_Distortion/100
    FXGlitch2,     // 6.408：CameraFilterPack_FX_Glitch2（gl2_01.asm）
                   //   用中心亮度 + uv 哈希做分形混合，得 RGB 增益 (r1.xyz)；
                   //   out = r2*(1 + Glitch*(r1-1))，Glitch 是唯一参数（_TimeX 在 shader 里没被读）
                   //   横向三分量取样（R 左、G 中、B 右，间距 RGB），再减 0.04*cos(800y)
                   //   amp = 0.05*((sin(12t)*0.5+1)*((1+cos(6t))*0.5))^3；R/G 取右移采样的 R 通道，
                   //   B 取中心图 G 通道（原版通道错位，按 asm 原样复刻）

                   //   Fade=cb0[3].x 是最终 lerp 系数
    WideScreenH,
    WideScreenV,
    Vignette,
    HueRotate,
    NoiseTV3,   // CameraFilterPack_Noise_TV_2/3、TV_Noise 家族（电视雪花转场）
    GlowColor,  // CameraFilterPack_Glow_Glow_Color（红雾来源，HORB0038）
    Glow,       // CameraFilterPack_Glow_Glow
    Arcade,     // CameraFilterPack_TV_ARCADE（CRT 桶形+扫描线，floor 4316 起）
    RadialBlur, // CameraFilterPack_Blur_Radial_Fast（radial_fast_0_1.dxbc）
    PlanetMars, // CameraFilterPack_TV_PlanetMars（planetmars_ps.asm）
    BrightContrastSat, // CameraFilterPack_Color_BrightContrastSaturation（bcs_1.asm）
    BlurHole,   // CameraFilterPack_Blur_BlurHole（CameraFilterPack_BlurHole_1.asm）
    OldMovie2,  // CameraFilterPack_TV_Old_Movie_2（CameraFilterPack_TV_Old_Movie_2_1.asm）
    RadialBlur16, // CameraFilterPack_Blur_Radial（blur_radial_1.asm，16-tap）
    GradTherma,   // CameraFilterPack_Gradients_Therma（therma_1.asm）
    GradNeon,     // CameraFilterPack_Gradients_NeonGradient（neon_1.asm）
    MotionBlur,   // UnityStandardAssets CameraMotionBlur（filterType=Reconstruction，pass 2/3/4）
    BlurGaussian, // CameraFilterPackLegacy_Blur_GaussianBlur（blur_gaussianblur_1.asm，两趟 5-tap）
    BlurFocus,    // CameraFilterPackLegacy_Blur_Focus（blur_focus_1.asm，径向拖尾）
    Sharpen,      // CameraFilterPackLegacy_Sharpen_Sharpen（sharpen_sharpen_1.asm，5 点 unsharp + 局部钳位）
    Compression,  // CameraFilterPackLegacy_TV_CompressionFX（tv_compressionfx_1.asm，24×19 宏块水平抖动）
    Neon,         // CameraFilterPackLegacy_Edge_Neon（edge_neon_1.asm，Sobel 幅值：整屏只剩边缘）
    LED,          // CameraFilterPackLegacy_TV_LED（tv_led_1.asm，RGB 子像素网格 + 竖直扫描线调制）
    Blizzard,     // CameraFilterPackLegacy_Blizzard（blizzard_1.asm，5 采雪花贴图叠加，强度恒满）
    Rain,         // CameraFilterPackLegacy_Atmosphere_Rain（atmosphere_rain_1.asm，5 级级联雨贴图 + K² 混合）
    Static,       // CameraFilterPackLegacy_Noise_TV（noise_tv_leg_1.asm，电视雪花：lerp(src, 贴图滚动, Fade)）
    EarthQuake,   // CameraFilterPack/FX_EarthQuake（eq_p1.asm，整屏 uv 随机平移，15 Hz 重掷）
    // 6.375：CameraFilterPack/AAA_SuperComputer 独立出来。
    //   ⚠ 此前 `has("SuperComputer")` 并进 Glitch（借用映射），而 SUPERMIX 里 **49 条全是 enabled=false**，
    //   其中 31 条落在 Glitch 正开着的时候 ⇒ 把 Glitch 误关了。原版这里关的是 SuperComputer 组件，
    //   不碰 Glitch。全库扫一遍：98 条 SuperComputer 事件（SUPERMIX 49 + 其 backup 49）**没有一条开启**。
    SuperComputer,
    // 6.376：CameraFilterPack/Edge_Edge_filter（edge_p1.asm，中心 + amp·|∇| 的加性绿描边）
    EdgeEdge,
    // 6.376：CameraFilterPack/Color_Switching（cs_p1.asm，6 路通道 swizzle，模式走 filter_Color）
    ColorSwitching,
    // 6.378：CameraFilterPack/Colors_RgbClamp（rgbclamp_p1.asm，逐通道 [Start,End] + 整体 [RGB_Start,RGB_End] 链式钳制）
    ColorsRgbClamp,
    ExtraRotation,   // 6.379：CameraFilterPack_EXTRA_Rotation（整幅画面位移+旋转）
    Dissipation,     // 6.380：CameraFilterPack_Distortion_Dissipation（60 tap 扭曲消散）
    FullColors,      // 6.381：CameraFilterPack_Colors_Adjust_FullColors（3×3 矩阵 + 常量）
    ElectricGradient,// 6.382：CameraFilterPack_Gradients_ElectricGradient（按亮度渐变着色）
    // 6.393：CameraFilterPack_Light_Water2（light_water2_1.asm，三次 8 旋转叠加算 u/v，
    //   再用 b^(a·200000) 做亮度增益 + 波纹位移）。此前被并进 Waves（chart.cpp 旧映射）⇒ 幅度只 1/3。
    LightWater,
    // 6.395：legacy 家族里谱面真实用到的唯二两支（其余 14 项全库零使用，按口径不做）
    //   Funk      → CameraFilterPackLegacy_FX_Funk（扫谱：NceS - Burn/main.adofai floor=2 起 enabled）
    //   EightiesTV→ CameraFilterPackLegacy_TV_80（扫谱：Hiraeth - HyuN/level.adofai floor 0→774）
    //   两者的 shader 真值分别是 temp\rdc\ps\funk_398.asm、e80_398.asm（ps_4_0 全式）。
    Funk,
    EightiesTV,
    // 6.398：CameraFilterPack_Colors_Brightness（bright_1.asm）
    //   out = (B<1) ? src*B : src+(B-1)，B = _Brightness（组件 .ctor 缺省 1.5）
    ColorsBrightness,
    // 6.399：CameraFilterPack_Colors_BleachBypass（bleach_ps.asm，path_id 2914）
    //   漂白旁路：L=0.25R+0.65G+0.10B，k=sat((L-0.45)*10)，out=c*(1-V)+V*lerp(2cL, screen, k)
    BleachBypass,
    // 6.414：Gradients 族 6 支（每支独立 shader，共用骨架）
    //   骨架：c=tex(uv)；lum=dot(c,(.2126,.7152,.0722))；L=lum+Switch*(1-2lum)；
    //         grad=<各支>；out=c+Fade*(grad-c)
    //   cb0[2] = (_TimeX, _Value=Switch, _Value2=Fade, _)，Switch/Fade 是百分数（/100）
    GradAnsi,      // gansi_01.asm：q1=round(L*8|L*4|L*2)；q2=round(q1*0.5)；g=q1-2*q2（每通道 ±1/0）
    GradDesert,    // gdes_01.asm：分段渐变（x>0.4 走 sqrt+smoothstep 分支，否则多项式）
    GradFire,      // gfire_01.asm：g=max(a^5*0.06, exp(log(min(L*1.02,1))*(1.7,25,100)))，a=max(1-|L-0.35|,0)
    GradHue,       // ghue_01.asm：t=frac(L+(1,2/3,1/3))；g=sat(|t*6-3|-1)
    GradStripe,    // gstripe_01.asm：q=round(L*32)；g=round(q*0.5)；g=(q-2g)*0.2+0.8（标量）
    GradTech,      // gtech_01.asm：g=exp(log(L+0.01)*(120,10,180))
    // 6.415：Edge 四支（ebl/egold/esob/esig_01.asm，全部 ps_4_0，无 _TimeX 读）
    //   BL：5×5 核（中心 24，其余 -1，步长 0.01），sum 三通道和 < 2.4 → 黑
    //   Golden：四角 ±1.5 px 亮度差 → sqrt(max|d|)*(4.5,1.8,-1.5)+(0.1,0.18,0.3)
    //   Sobel：3×3 的 length(c) Sobel，out=sqrt(gx²+gy²)
    //   Sigmoid：3×3（中心 8，其余 -1）三通道和 /(10-Gain)-0.18 → 2*(1-sigmoid(12.984256*x))
    EdgeBlackLine,
    EdgeGolden,
    EdgeSobel,
    EdgeSigmoid,
    // 6.416：CameraFilterPack/TV_Old（tvo_01.asm）—— 暗角 + 行抖动 + 红色渗透
    //   CameraFilterPack/TV_Rgb（tvrgb_01.asm）—— 6*Distortion 像素为一格的 CRT 子像素栅格
    TVOld,
    TVRgb,
    // 6.417：CameraFilterPack/Drawing_Laplacian（dlap_01.asm）
    //   out = 16*center - Σ(16 个邻域点)；r+g+b < 2.4 → 黑
    DrawingLaplacian,
    // 6.420：CameraFilterPackLegacy_FX_8bits_gb（f8gb_01.asm）
    //   IL：Blit 到 160×144 临时靶（Point）再放大 ⇒ 格 12×7.5 px；GameBoy 四色 + 抖动
    FX8bitsGb,
    // 6.421：CameraFilterPack_Drawing_Toon（dtoon_01.asm）
    //   4 抽头 Laplacian 边缘 + 6 级 posterize + 按亮度分档上色；参数 Threshold / DotSize
    DrawingToon,
    // 6.422：CameraFilterPack_Drawing_Comics（dc_01.asm）
    //   灰度 smoothstep + 深绿块改红；参数 _DotSize（.ctor 0.5）
    DrawingComics,
    // 6.423：CameraFilterPack_Drawing_Lines（dl_01.asm）
    //   亮度取 max(rgb)*S 后按 (P+345.678)*(u+v+500) 的哈希抖动决定 ceil/round，再 /S
    DrawingLines,
    // 6.425：CameraFilterPack_FX_Grid（fxg_01.asm）
    //   60x35.3 网格线上按局部亮度画暗绿线；参数 _Distortion（.ctor 1.0）
    FXGrid,
    // 6.426：CameraFilterPack_FX_Scan（fxs_01.asm）
    //   按 u 的 4 倍斜率做竖带：R 低于 4x-S 直通，4x±S 内取偏移采样并 +1/-1/-1
    FXScan,
    // 6.427：CameraFilterPack_Colors_Threshold（q_Colors_Threshold_01.asm）
    //   lum = dot(c, 0.33)；x = saturate((lum - Threshold)*999.999939)；out = x*x*(3-2x)
    ColorsThreshold,
    // 6.430：CameraFilterPack_Colors_NewPosterize（q_Colors_NewPosterize_01.asm）
    //   c^Gamma → floor(c*Colors)/Colors → ^(1/Gamma)；输出再乘 (0.399, Green_Mod, 0.314)
    ColorsNewPosterize,
    // 6.431：CameraFilterPack_Colors_Adjust_ColorRGB（colrgb.asm 31 行）
    //   out.rgb = src.rgb + (Red, Green, Blue) + Brightness
    ColorsAdjustColorRGB,
    // 6.433：CameraFilterPack_Color_RGB（color_rgb.asm 31 行）：out = src * _ColorRGB
    ColorRGBMul,
    // 6.434：CameraFilterPack_FX_Mirror（fx_mirror.asm 35 行，无参数，uv 四象限镜像）
    FXMirrorFlag,
    // 6.435：CameraFilterPack_Colors_DarkColor（darkcolor asm 35 行）：out = lerp(src, src·(r+g+b), Colors)
    ColorsDarkColor,
    // 6.436：CameraFilterPack_Color_YUV（color_yuv_01.asm 44 行）：RGB→YUV→RGB，Y/U/V 三个偏移
    ColorYUV,
    // 6.437：CameraFilterPack_Colors_HSV（colors_hsv_01.asm 59 行）：色相旋转矩阵
    ColorsHSV,
    // 6.438：Distortion_Heat（484 B，8 条指令）：uv += tex.rg / _Distortion
    DistortionHeat,
    // 6.439：Film_ColorPerfection（660 B）：sigmoid 反差 + gamma
    FilmColorPerfection,
    // 6.440：Distortion_BigFace（672 B）：径向放大
    DistortionBigFace,
    // 6.441：Distortion_Lens（684 B）：p=uv-中心, 归一化后按 _Distortion·0.1 反向偏移
    DistortionLens,
    // 6.442：FX_Spot（688 B）：以 (0.5,0.5) 为心、半径外的暗角
    FXSpot,
    // 6.443：TV_Videoflip（472 B）：uv.y += _TimeX 后取小数，做竖向错位
    TVVideoflip,
    // 6.444：Distortion_Flush（960 B）：uv 沿 (1,1) 方向整体推移 cos(phase)*(px-py)
    DistortionFlush,
    // 6.446：FX_Dot_Circle（796 B）：按 Value 分格取格角颜色画点阵
    FXDotCircle,
    // 6.447：Fly_Vision（772 B）：用偏移图把屏幕按方向推开
    FlyVision,
    // 6.449：FX_ZebraColor（1828 B）：按 (v+T)/Value 做黑白条纹 + 颜色缩放
    FXZebraColor,
    // 6.450：TV_WideScreenCircle（vig_circle_1.asm）：径向圆形遮罩，圆外压黑
    WideScreenCircle,
    // 6.451：TV_WideScreenHV（vig_hv_1.asm）：x/y 分离距离遮罩，外侧压黑
    WideScreenHV,
    // 6.452：Vision_Tunnel（vig_tunnel_1.asm）：极坐标隧道扭曲 + 角度条纹重复双采样混合
    VisionTunnel,
    // 6.576：legacy SetFilter "FiftiesTV" → CameraFilterPackLegacy_TV_50（TV_50_1.asm），与
    //   EightiesTV(TV_80) 同族。**必须放在 GenFirst 之前**：GenFirst..Count-1 整段由 eval.cpp
    //   L609 的通用批量通道接管（`filter_id >= GenFirst` 直接 continue），追加在尾部会被它吞掉，
    //   派发分支永远进不去（6.576 踩过：画面有 TV 效果但 _TimeX 恒 1）。
    FiftiesTV,
    // 6.577：legacy SetFilter "HexagonBlack" → CameraFilterPackLegacy_FX_Hexagon_Black（PS 60 行）。
    //   强度不走 intensity 原值而是 `max(0.2, I)`（ffxSetFilterPlus.cs:161），所以必须单开字段，
    //   不能塞进通用通道的单一 target。同样必须在 GenFirst 之前。
    HexagonBlack,
    // 6.579：legacy SetFilter "OilPaint" → CameraFilterPackLegacy_Pixelisation_OilPaint
    //   （PS 100 行，pixelisation_oilpaint_1.asm）。`_Value` 是**像素步长**（asm L28 `cb0[4].x / cb0[3].xy`），
    //   而 ffxSetFilterPlus.cs:178 直传谱面 intensity（0..100）⇒ 满强度步长 100 px，方块极明显。
    //   不接受 TimeX（asm 只读 cb0[3]/cb0[4]），但组件 Update 里 _Value 会跟 ChangeValue 联动，见 TU 注释。
    OilPaint,
    // FallingPetals（SetFilter "Petals" / "PetalsInstant"：纯 CPU 粒子，不走 post）
    Petals,
    PetalsInstant,
    // ---- 批量通用通道（GenFirst..Count-1 统一走 VfxState::gen[] + PostConstants::gp[]）----
    GenFirst,
    DistortionAspiration,
    DistortionBlackHole,
    DistortionWaterDrop,
    VisionAura,
    VisionAuraDistortion,
    VisionCrystal,
    VisionDrost,
    VisionPlasma,
    VisionWarp,
    VisionWarp2,
    AAASuperHexagon,
    SpecialBubble,
    RetroLoading,
    AtmosphereSnow8bits,
    OculusNightVision1,
    OculusNightVision2,
    OculusNightVision3,
    OculusNightVision5,
    OculusThermaVision,
    NightVision4,
    NightVisionFX,
    AlienVision,
    TV50,
    TVTiles,
    TVVcr,
    TVVideo3D,
    FXAscii,
    FXDarkMatter,
    FXDigitalMatrix,
    FXDigitalMatrixDistortion,
    FXDrunk,
    FXDrunk2,
    FXHexagon,
    FXHexagonBlack,
    FXHypno,
    FXInverChromiLum,
    FXPlasma,
    FXScreens,
    FXSuperDot,
    FX8bits,
    DrawingCellShading,
    DrawingCellShading2,
    DrawingCrosshatch,
    DrawingCurve,
    DrawingEnhancedComics,
    DrawingManga,
    DrawingMangaColor,
    DrawingMangaFlash,
    DrawingMangaFlashColor,
    DrawingMangaFlashWhite,
    DrawingManga2,
    DrawingManga3,
    DrawingManga4,
    DrawingManga5,
    DrawingNewCellShading,
    AAAWaterDrop,
    DrawingBluePrint,
    DrawingPaper,
    DrawingPaper2,
    DrawingPaper3,
    EyesVision1,
    EyesVision2,
    OldFilmCutting1,
    OldFilmCutting2,
    TVBrokenGlass,
    TVBrokenGlass2,
    TVHorror,
    // 6.531：g8 缺失项补实现（走 gen 批量通道：gp0..gp7 + gen_time，无需新 PostConstants 字段）
    //   DistortionTwist       ← distortion_twist_01.asm（ℓ₂ 带内旋转）
    //   DistortionTwistSquare ← distortion_twist_square_01.asm（ℓ₄ 带内旋转）
    //   FlipScreen            ← flipscreen.asm（x/y 镜像）
    //   LightWaterOld         ← light_water_1.asm（旧版 Light_Water：波纹位移 + 加色）
    DistortionTwist,
    DistortionTwistSquare,
    FlipScreen,
    LightWaterOld,
    PolarScreen,
    ColorAdjustLevels,
    ColorChromaticPlus,
    ConvertNormal,
    DistortionShockWaveManual,
    TVMovieNoise,
    BrokenSimple,
    BrokenSpliter,
    FXPsycho,
    GlitchMozaic,
    BlurRegular,
    LightRainbow,
    LightRainbow2,
    PixelisationDot,
    TVVintage,
    DistortionNoise,
    GradientsRainbow,
    TVVHSRewind,
    TVArcade3,
    VisionRainbow,
    VisionPsycho,
    BlurBloom,
    BlurDitherOffset,
    BlurSteam,
    TVArcade2,
    VHSTracking,
    PixelisationOilPaintHQ,
    FXGlitch3,
    TVOldMovie,
    AtmosphereRainPro,
    TVArcadeFast,
    PixelisationOilPaint,
    DistortionShockWave,
    NoiseTV,
    Count
};

enum TileIconFlags : uint8_t {
    ICON_NONE          = 0,
    ICON_TWIRL         = 1 << 0,
    ICON_SPEED_UP      = 1 << 1,
    ICON_SPEED_DOWN    = 1 << 2,
    ICON_THREE_PLANETS = 1 << 3,
    ICON_TWO_PLANETS   = 1 << 4,
    ICON_CAMERA        = 1 << 5,
    ICON_PAUSE         = 1 << 6,
    ICON_SPEED_DOUBLE  = 1 << 7,
};

// Compact POD struct for cache-friendly & mmap-friendly storage (~48 bytes/tile)
struct Tile {
    double x;
    double y;
    double bpm;          // signed: >0 CW, <0 CCW
    int64_t t_ns;        // cumulative arrival timestamp in nanoseconds (countdown starts at 0, first hit at countdown_ns)
    int64_t dt_ns;       // duration from previous tile to this tile
    float angle_deg;     // 0..360 or 999 for midspin
    float start_deg;     // orbiting planet start angle when leaving previous tile
    float scale;         // 1.0 = 100%
    float opacity;       // 1.0 = 100%
    // HORB0030：本砖是 Hold 时，长条在世界里的砖数长度；0 = 普通砖
    // SRC: scnGame.cs:488-500 `holdDistance=(duration*2+1)*distanceMultiplier/100`（砖），
    //      `holdLength=duration`（拍）。原版把 Hold 砖的砖体沿出口方向拉长这么多格。
    float hold_tiles;
    float rot_deg;       // visual tile rotation
    uint8_t planets;      // 2 or 3
    uint8_t is_midspin;   // 0 or 1
    uint8_t icon_flags;   // TileIconFlags bitmask
    uint8_t pivot_parity; // 0=Red, 1=Blue, 2=Green
    uint32_t track_color; // RGBA/ABGR color from settings / ColorTrack
    uint8_t track_style;  // TrackStyle
    uint8_t hide_icon;    // 0 or 1 from Hide.hideTileIcon
    // 0 = 用 settings 里的全局轨道颜色；k>0 = color_segs[k-1]（ChangeTrack 逐段换色）。
    // 原来这里是 pad_tile[2]，长度不变，Tile 仍是 72 字节。
    uint32_t color_seg;
    // HORB0050：轨道手性（= scrFloor.isCCW 的取反，Twirl 处翻转）。
    // SRC: scrFloor.cs:504 `isCCW=false` 默认；scnGame.cs:1616 `planetarySystem.isCW = !isCCW`；
    //      scrPlanet.cs:383 `angle = snappedLastAngle + (songpos-lastHit)/crotchet*PI*speed*(isCW?1:-1)`。
    //      渲染层用 dir = sign(bpm) * chir 决定绕砖扫角方向。
    int8_t chir;
    // HORB0075：Hold 全链路字段（与 hold_tiles 配合，80 B 对齐）
    //   hold_flags: bit0 = landingAnimation, bit1 = HoldReleaseShort(尾砖), bit2 = HoldReleaseLong(尾砖)
    //   hold_length: -1 = 非 Hold，>= 0 = Hold duration（拍）
    uint8_t hold_flags;
    int16_t hold_length;
    // HORB0077：SetPlanetRotation（编辑器中文名"设置星球轨道"）逐砖状态
    // SRC: scnGame.cs:385-387 事件写 planetEase / planetEaseParts / planetEasePartBehavior；
    //      scnGame.cs:635-637 逐砖落库；消费端 scrPlanet.cs:460 scrMisc.EasedAngle。
    //   planet_ease = EaseType（0 = Linear ⇒ 原版 `if (rotationEase != Ease.Linear)` 不缓动）
    //   planet_ease_parts <= 0 不缓动（scrMisc.cs:458，无 128 上限）；planet_ease_behavior: 0 = Mirror, 1 = Repeat
    uint8_t planet_ease = 0;
    uint8_t planet_ease_behavior = 0;
    uint8_t icon_outline = 0;
    // 三球队列与切换打包（bits 0..1: p1 公转球, 2..3: p2 第三球/3=无, 4..5: mp_dead 3→2爆炸球/3=无,
    //   bit 6: mp_added 2→3新增, bit 7: prev_midspin 前砖为中旋）
    uint8_t planet_order = 0x31;
    // HORB0077：ScaleMargin（编辑器中文名"定时窗口大小"）逐砖判定窗缩放
    // SRC: scnGame.cs:595 `num8 = item5.GetFloat("scale") / 100f`；:632 `floor4.marginScale = num8`；
    //      scrFloor.cs:320 字段初值 1.0。
    float margin_scale = 1.0f;
    // SRC: scnGame.cs:638/677 `floor4.stickToFloor`（行星/装饰是否跟随移动旋转砖）
    uint8_t stick_to_floor = 0;
    // 6.648：Pause 的另两个量（scnGame.cs:1149-1159 一次写三个进 floor）。
    //   pause_corr = floor.angleCorrectionType（-1 Backward / 0 None / 1 Forward，scrFloor.cs:301 初值 -1）。
    int8_t pause_corr = -1;
    // 6.697：FreeRoam 的命中音（scnGame.cs:1172-1173）。-1 = 没写这个键。
    int8_t fr_snd_on = -1;
    int8_t fr_snd_off = -1;
    // SRC: scnGame.cs:1176-1177/1262 `floor7.radiusScale`（ScaleRadius 逐砖轨道半径倍率）
    float radius_scale = 1.0f;
    // SRC: scnGame.cs:1152/1165 `floor7.extraBeats`（Pause + FreeRoam 额外拍数，供行星多转 extraBeats*180°）
    float extra_beats = 0.0f;
    // pause_ticks = floor.countdownTicks：暂停末尾 countdownTicks 下"倒数"击打
    int32_t pause_ticks = 0;
    int32_t planet_ease_parts = 1;

    uint8_t planet_next() const { return planet_order & 0x3u; }
    uint8_t planet_third() const { return (planet_order >> 2) & 0x3u; }
    uint8_t mp_dead_id() const { return (planet_order >> 4) & 0x3u; }
    bool mp_added() const { return (planet_order & 0x40u) != 0; }
    bool prev_midspin() const { return (planet_order & 0x80u) != 0; }
};
static_assert(sizeof(Tile) == 112, "Tile must stay 112B for EX4096 RSS");

struct CameraEvent {
    int32_t floor;
    int64_t t_ns;
    int64_t duration_ns;
    CamRelativeTo relative_to;
    EaseType ease;
    uint8_t has_pos;
    uint8_t has_rot;
    uint8_t has_zoom;
    uint8_t pad[3];
    double pos_x;
    double pos_y;
    double rot;
    double zoom;
};

struct FlashEvent {
    int64_t t_ns;
    int64_t duration_ns;
    uint32_t start_color;
    uint32_t end_color;
    float start_opacity;
    float end_opacity;
    uint8_t plane; // 0 = Background, 1 = Foreground
    EaseType ease;
    uint8_t pad[2];
    // 6.742：被条件槽收编 -> 不进时间轴（原版 scnGame.cs:1795-1819 把它从 effects 摘掉）
    bool manual_only = false;
};

struct ShakeEvent {
    int64_t t_ns;
    int64_t duration_ns;
    float strength;
    float intensity;
    uint8_t fade_out;
    EaseType ease;
    uint8_t pad[2];
    // 6.742：被条件槽收编 -> 不进时间轴（原版 scnGame.cs:1795-1819 把它从 effects 摘掉）
    bool manual_only = false;
};

struct BgColorEvent {
    int64_t t_ns;
    uint32_t color;
    uint32_t flags;   // bit 0: has_bg_image (CustomBackground bgImage 非空)
    // 6.315：CustomBackground 的 bgImage / imageColor。image_id < 0 = 该事件没指定图，沿用上一张。
    int32_t image_id = -1;
    uint32_t image_color = 0xFFFFFFFF;
    uint8_t bg_display_mode = 0;   // 0=FitToScreen 1=Unscaled 2=Tiled（BgDisplayMode）
    uint8_t bg_lock_rot = 0;
    uint8_t bg_loop = 0;
    float bg_scaling = 1.0f;       // scalingRatio / 100
    float orig_w = 0.0f, orig_h = 0.0f;
    uint8_t bg_image_smoothing = 1;
    float bg_parallax_x = 100.0f, bg_parallax_y = 100.0f;
    // 6.742：被条件槽收编 -> 不进时间轴（原版 scnGame.cs:1795-1819 把它从 effects 摘掉）
    bool manual_only = false;
    std::string event_tag;
    int32_t floor = -1;
    int32_t origin_floor = -1;
};

struct BloomEvent {
    int64_t t_ns;
    int64_t duration_ns;
    float threshold;
    float intensity;
    uint32_t color;
    uint8_t enabled;
    EaseType ease;
    uint8_t pad[2];
    // 6.742：被条件槽收编 -> 不进时间轴（原版 scnGame.cs:1795-1819 把它从 effects 摘掉）
    bool manual_only = false;
};

struct ScalePlanetEvent {
    int64_t t_ns;
    int64_t duration_ns;
    float scale;
    uint8_t target; // 0=All, 1=Fire, 2=Ice, 3=Green
    EaseType ease;
    uint8_t active_mask; // 触发时刻在场 planetList 掩码（bit0=Red, bit1=Blue, bit2=Green）
    uint8_t pad;
    // 6.742：被条件槽收编 -> 不进时间轴（原版 scnGame.cs:1795-1819 把它从 effects 摘掉）
    bool manual_only = false;
};

struct ScaleRadiusEvent {
    int64_t t_ns;
    float scale;
    uint32_t pad;
    // 6.742：被条件槽收编 -> 不进时间轴（原版 scnGame.cs:1795-1819 把它从 effects 摘掉）
    bool manual_only = false;
};

struct MoveTrackEvent {
    int64_t t_ns;
    int64_t duration_ns;
    int32_t start_floor;
    int32_t end_floor;
    float dx;
    float dy;
    float rot_deg;
    float scale;
    float opacity;
    uint8_t has_dx;
    uint8_t has_dy;
    uint8_t has_rot;
    uint8_t has_scale;
    uint8_t has_opacity;
    EaseType ease;
    uint8_t has_scale_y = 0;
    uint8_t pad = 0;
    int32_t gap_length = 0;
    float scale_y = 1.0f;
};

// 原版 ChangeTrack（scnGame L608-624）：从事件那块砖起，整套"轨道颜色状态"被换掉，
// 一直延续到下一个 ChangeTrack —— 等价于把 settings 里那组 trackColor* 字段
// 在谱面中途重新赋值一遍（trackColor/secondaryTrackColor/trackColorType/
// trackColorAnimDuration/trackColorPulse/trackPulseLength/trackStyle）。
// startOfColorChange = 事件砖的 seqID，Stripes 的奇偶从这里重新开始数。
struct ColorSeg {
    int32_t first;            // 起始砖（含）
    int32_t start_of_change;  // 原版 startOfColorChange
    uint32_t color1;          // ABGR，和 ChartSettings::track_color 同序
    uint32_t color2;          // 原版 secondaryTrackColor
    float anim_dur;           // trackColorAnimDuration（秒）
    float pulse_len;          // trackPulseLength（砖数）
    uint8_t type;             // TrackColorType（0 Solid/1 Stripes/2 Glow/3 Blink/4 Switch/5 Rainbow/6 Volume）
    uint8_t pulse;            // TrackColorPulse（0 None/1 Forward/2 Backward）
    uint8_t style;            // TrackStyle
    uint8_t pad[3];
    // 原版 ChangeTrack 的 trackTexture / trackTextureScale：0 = 用默认砖面贴图，
    // k>0 = Chart::track_textures[k-1]。比例含义同原版 customTextureScale（1 = 一砖一次重复）。
    int32_t tex_index;
    float tex_scale;
    float glow = 100.0f;      // trackGlowIntensity（百分比）
};

struct RecolorTrackEvent {
    int64_t t_ns;
    int64_t duration_ns;
    int32_t start_floor;
    int32_t end_floor;
    uint32_t color;
    uint8_t style;
    uint8_t has_color;
    uint8_t has_style;
    EaseType ease;
    float glow;
    uint8_t has_glow;
    uint8_t pad_rc[3];
    uint32_t color_seg = 0;
    int32_t gap_length = 0;
    // Stripes 用：目标双色 + 生效的 TrackColorType（见 post\vfx.h TileRecolorActive 同名字段）
    uint32_t color2 = 0xFFFFFFFF;
    uint8_t has_color2 = 0;
    uint8_t type = 0;
    // 6.645：type≥2（Glow/Blink/Switch/Rainbow/Volume）不是"补间到一个固定色"，原版
    //   scrFloor.ColorFloor L1806-1849 把整组 specialColor* 写进**砖**，再由 scrFloor.Update
    //   L1244-1288 用 `Time.time + specialTimeOffset` 每帧重算 → 必须把 animDuration /
    //   pulse / pulseLength 一起带下去，渲染端才能复现同一条波形。
    uint8_t pulse = 0;              // TrackColorPulse（0 None / 1 Forward / 2 Backward）
    uint8_t pad_rc2[3] = {0};
    // 6.695：trackColorAnimDuration（秒，**已除 song.pitch**）。原版 ColorFloor 收到的是
    //   `num3 / cond.song.pitch`（ffxRecolorFloorPlus.cs:119、ffxChangeTrack.cs:43），而相位基
    //   是**墙钟** `Time.time`（scrFloor.cs:1245）——我方 hud.time_sec 就是音频帧/采样率，同样是墙钟
    //   （音频只按 pitch 重采样、不按 speed），所以只要解析期把 pitch 除掉，两边周期恒等。
    //   旧注释"已除 pitch"字样在，代码却没除（pitch≠100% 时周期慢 1/pitch 倍）。
    float anim_dur = 1.0f;
    float pulse_len = 1.0f;         // trackPulseLength（砖数，>=1）
    // 6.699：RecolorTrack 的 trackTexture / trackTextureScale（ffxRecolorFloorPlus.cs:143-155）。
    //   原版 StartEffect 对区间内每块砖直接 `customTexture = texture`（不补间，事件时刻同帧生效），
    //   所以这里跟着事件走、由渲染端按"最晚一条已生效事件"取，而非烘进段色。
    int32_t tex_index = 0;          // 0 = 不动；>0 = Chart::track_textures[k-1]
    float tex_scale = 1.0f;
    uint8_t has_tex = 0;
};

struct FilterEvent {
    int64_t t_ns;
    int64_t duration_ns;
    float intensity;
    uint8_t filter_id;
    uint8_t enabled;
    uint8_t disable_others;
    EaseType ease;
    // CameraFilterPack_Blur_Movie 的真实参数（filterProperties 原始值，未做单位换算）
    float cp_radius;   // filter_Radius（float 字段，单位 %）→ 用时 /100
    float cp_factor;   // filter_Factor（float 字段，单位 %）→ 用时 /100
    int32_t cp_fast;   // filter_FastFilter（int 字段，原样）
    uint8_t cp_movie;  // 1 = 这一条是 Blur_Movie
    // HORB0029：CameraFilterPack_TV_Chromatical2 的真实参数（filterProperties 原始值，未换算）
    // 原版 ffxSetFilterAdvancedPlus.cs:195 对 float 字段统一 /100（RDEditorUtils.UnitMultiplier("%")），
    // 所以这里存原始百分比，运行时再 /100。
    float cp_aber;       // filter_Aberration
    float cp_fade;       // filter_Fade
    float cp_zoomfade;   // filter_ZoomFade
    float cp_zoomspeed;  // filter_ZoomSpeed
    uint8_t cp_chroma;   // 1 = 这一条是 TV_Chromatical2（色差是它的 _Value 字段，不是 legacy Offset）
    // CameraFilterPack_Noise_TV_3（电视雪花）：filterProperties 原始百分比，未换算。
    // shader 端语义（noise_tv3_p1.asm）：
    //   out = lerp(noise, main, _Value) + _Value2*main   （_Value=Fade, _Value2=Fade_Additive）
    //   uv.x += main.r * _Value3 / 32                    （_Value3=Fade_Distortion）
    float cp_tvfade;    // filter_Fade
    float cp_tvadd;     // filter_Fade_Additive
    float cp_tvdist;    // filter_Fade_Distortion
    uint8_t cp_tvnoise; // 1 = Noise_TV_2 / Noise_TV_3 / TV_Noise 家族
    // HORB0038：CameraFilterPack_Glow_Glow_Color / Glow_Glow
    // SRC: il_all.txt:15887（组件 IL）——OnRenderImage 把 Amount / Threshold / Intensity /
    //      Precision / GlowColor 原样 SetFloat 到 `_Amount` / `_Value1` / `_Value2` / `_Value3` / `_GlowColor`；
    //      `_ScreenResolution = (Screen.width/FastFilter, Screen.height/FastFilter)`，
    //      `_Amount` 在 shader 里除的是这个**降采样宽**（ggc_1/ggc_3：`div r1.y, cb0[2].y, cb1[6].x`）。
    //      filter_* 的浮点字段按 ffxSetFilterAdvancedPlus.cs:195 统一 /100（单位 %），
    //      但 Amount 是像素量（谱面 2000 / 701），不除 100。
    float cp_amount;    // filter_Amount（像素）
    float cp_thr;       // filter_Threshold（%）
    float cp_prec;      // filter_Precision（%）
    float cp_glowint;   // filter_Intensity（%）
    uint32_t cp_rgb;    // filter_GlowColor 的 RRGGBB（缺省 0xFFFFFF）
    uint8_t cp_glow;    // 1 = 这一条是 Glow 家族
    // HORB0040：CameraFilterPack_TV_WideScreen* 的 filter_Smooth（%，<0 = 该字段没出现）
    // SRC: ffxSetFilterAdvancedPlus.cs:446-451（filter_Smooth → 组件字段 Smooth）
    //      + temp\ws_h.asm（shader 用 cb0[2].z 当过渡宽度 Y）
    float cp_smooth;
    // 6.398：CameraFilterPack_Colors_Brightness 的 filter__Brightness（原始百分比，<0 = 没出现）
    //   SRC: IL temp\evidence\shaders\il_all.txt:5065 —— OnRenderImage 里 SetFloat("_Val", _Brightness)，
    //   .ctor 缺省 _Brightness = 1.5（⇒ 无 props 时画面 +0.5，不是恒等）
    float cp_bright;
    // 6.399：CameraFilterPack_Colors_BleachBypass 的 filter_Value（原始百分比，<0 = 没出现）
    //   SRC: IL il_all.txt:4962 —— OnRenderImage 只 SetFloat "_TimeX"/"_Value" + SetVector "_ScreenResolution"；
    //   shader（bleach_ps.asm）只用 cb0[2].y 当 alpha 权重 ⇒ 那是 _Value（_TimeX 不被读）；
    //   .ctor Value = 1 ⇒ 无 props 时是 100% 漂白。
    float cp_bleach;
    // 6.415：CameraFilterPack_Edge_Sigmoid 的 filter_Gain（原始百分比，<0 = 没出现）
    //   SRC: IL temp\il_Edge_Sigmoid.txt:1152D OnRenderImage SetFloat("_Gain", Gain)，
    //   .ctor Gain = 3.0（IL 1159C ldc.r4 3.0000）；shader 用 cb0[4].x ⇒ 分母 (10 - Gain)
    //   另三支（BlackLine / Golden / Sobel）无参数，props 只需一条空 filterType。
    float cp_edge_gain;
    // 6.416：CameraFilterPack_TV_Rgb 的 filter_Distortion（百分比，<0 = 没出现）
    //   shader 里 `cell = 6*_Distortion` 像素；.ctor Distortion = 1.0（IL 1A6C3）
    float cp_tvrgb_dist;
    // 6.420：FX_8bits_gb 的 filter_Brightness（= _Distortion，加在采样色上；0 → IL 强制 0.001）
    float cp_gb_bright;
    // 6.421：Drawing_Toon 的 filter_Threshold / filter_DotSize（.ctor 都是 1.0）
    float cp_toon_thr;
    float cp_toon_dot;
    // 6.422：Drawing_Comics 的 filter_DotSize（.ctor 0.5）
    float cp_comics_dot;
    // 6.423：Drawing_Lines 的 filter_Number（S）/ filter_Random（P），.ctor 都是 1.0/0.5
    float cp_lines_s;
    float cp_lines_p;
    // 6.425：FX_Grid 的 filter_Distortion（= cb0[2].y，.ctor 1.0）
    float cp_fxgrid_s;
    // 6.426：FX_Scan 的 filter_Size（.ctor 0.025）/ filter_Speed（.ctor 1.0）
    float cp_scan_size;
    float cp_scan_speed;
    // 6.427：Colors_Threshold 的 filter_Threshold（= _Distortion，.ctor 0.3）
    float cp_cthr;
    // 6.430：Colors_NewPosterize 的 filter_Gamma / filter_Colors / filter_Green_Mod
    float cp_np_gamma;
    float cp_np_colors;
    float cp_np_green;
    // 6.431：Colors_Adjust_ColorRGB 的 filter_Red/Green/Blue/Brightness（原始百分比，<0 = 未出现；.ctor 全 0）
    float cp_car_r;
    float cp_car_g;
    float cp_car_b;
    float cp_car_br;
    // 6.433：Color_RGB 的 filter_ColorRGB（hex 字符串 ⇒ 0xRRGGBB；.ctor (1,1,1,1) = 恒等）
    uint32_t cp_rgbcol;
    // 6.434：FX_Mirror（无参数，恒生效）
    // 6.435：Colors_DarkColor 的 filter_Colors（缺省 11，shader 里 cb0[2].y 即 _Value2）
    float cp_dc_col;
    // 6.436：Color_YUV 的 _Y/_U/_V（组件字段 public，/100 后进字段再 SetFloat）
    float cp_yuv_y, cp_yuv_u, cp_yuv_v;
    // 6.437：Colors_HSV 的 _HueShift/_Saturation/_ValueBrightness（.ctor 180/1/1）
    float cp_hsv_h, cp_hsv_s, cp_hsv_v;
    // 6.438：Distortion_Heat 的 Distortion（.ctor 35）/ 6.440：Distortion_BigFace 的 _Size(5)、Distortion(2.5)
    float cp_heat_dis, cp_bf_size, cp_bf_dis;
    // 6.439：Film_ColorPerfection 的 Gamma（缺省 0.55）
    float cp_cp_gamma;
    // 6.441：Distortion_Lens 的 CenterX/CenterY/Distortion（.ctor 只置 Distortion=1、Center 0）
    float cp_lens_cx, cp_lens_cy, cp_lens_dis;
    // 6.442：FX_Spot 的 Radius（public；center 是 Vector2，谱面写不进去，恒 (0.5,0.5)）
    float cp_spot_r;
    float cp_flush_value;
    float cp_dotc_n;
    float cp_fly_dist;
    float cp_fly_fade;
    float cp_zebra_value;   // 6.449：FX_ZebraColor 的 _Value（.ctor 3，public；shader 未引用）
    // HORB0044：这一条来自 SetFilterAdvanced（CameraFilterPack_*）还是 legacy SetFilter。
    // SRC: ffxSetFilterAdvancedPlus.cs:163-166 vs ffxSetFilterPlus.cs:70-84 —— 两个模块各有自己的
    //   filterToComp，disableOthers 只清掉"自己模块里用过"的滤镜。谱面 87.875 的
    //   SuperComputer(false, disableOthers) 属于 advanced 模块 ⇒ 会关掉 advanced 的 V/H，
    //   而 86.2-87.6 那串 legacy Fisheye(disableOthers) 不会碰 V（Mod DumpFx: 86.500 V 仍 enabled=True）。
    uint8_t advanced;
    uint8_t plane;   // 0 = Background, 1 = Foreground (default)
    uint8_t pad_f;
    float cp_movx;
    float cp_movy;
    // 6.376：CameraFilterPack_Color_Switching 的通道重排模式（filter_Color，int 0..5）。
    //   组件把 int 字段 Color 直接 SetFloat 到 `_Distortion`，shader 拿 cb0[2].y 做 6 路 swizzle 比较。
    float cs_mode;
    // 6.378：CameraFilterPack_Colors_RgbClamp 的 8 个上下限（filterProperties 原始百分比 0..100）。
    //   真值 rgbclamp_il.txt：每帧 SetFloat(_Value.._Value8) ⇐ Red_Start/Red_End/Green_Start/Green_End/
    //   Blue_Start/Blue_End/RGB_Start/RGB_End；.ctor 只赋 End 全 1.0，Start 是 C# 字段默认 0.0
    //   ⇒ 缺省 [0,1] 恒等。时间项 TimeX 不进 ps（>100 归零后未引用）。
    float clamp_r0, clamp_r1;   // Red_Start / Red_End
    float clamp_g0, clamp_g1;
    float clamp_b0, clamp_b1;
    float clamp_s0, clamp_s1;   // RGB_Start / RGB_End
    // 6.379：CameraFilterPack_EXTRA_Rotation 的三个自由度（filterProperties 原始百分比）。
    //   真值 extrarot_il.txt：每帧 SetFloat(_Value=-Rotation, _Value2=PositionX, _Value3=PositionY)；
    //   .ctor 只给 PositionX=PositionY=0.5（Value4=1.0 不进 ps）⇒ 缺省恒等。
    float er_deg;              // filter_Rotation（度，vfx 侧取负后进 shader）
    float er_px, er_py;        // PositionX/PositionY（0..100 百分比）
    // 6.376：EdgeEdge 三通道 Amplifier（组件字段 Red/Green/BlueAmplifier，float % ⇒ /100），未传置 0
    float edge_amp_r, edge_amp_g, edge_amp_b;
    // 6.375：SuperComputer _AlphaHexa（组件字段，float % ⇒ /100），未传置 0；末混 a=1−sc_alpha
    float sc_alpha;
    // 6.374：EarthQuake Speed/X/Y（组件字段，float % ⇒ /100），未传置 0；0 ⇒ 恒等
    float eq_speed, eq_x, eq_y;
    // 6.380：Distortion_Dissipation 唯一参数（组件 .ctor 缺省 1.0，ps 只读 cb0[2].y）
    float diss_val;
    // 6.381：Colors_Adjust_FullColors 的 3×3 矩阵 + 3 个常量（filterProperties 原始百分比）
    float fc_rr, fc_rg, fc_rb;
    float fc_gr, fc_gg, fc_gb;
    float fc_br, fc_bg, fc_bb;
    float fc_cr, fc_cg, fc_cb;
    // 6.382：Gradients_ElectricGradient 的 Switch/Fade（**不 /100**，.ctor 缺省各 1.0）
    float eg_switch, eg_fade;
    // 6.386：Waves 的 _TimeX（首个 Waves 启用时刻起的启用时长，不含 +1）
    float waves_time;
    // 6.450/6.451：TV_WideScreenCircle/HV 的 filter_Size（.ctor 0.55）/ filter_Smooth（.ctor 0.01）
    //   原始百分比，运行时 /100；StretchX/Y 事件未传且 ps 不读，不存。
    float cp_vig_size;
    // 6.452：Vision_Tunnel 的 _Value(.ctor .60) / _Value2(.40) / _Value3=Intensity(1)，原始百分比 /100
    float cp_tun_val;
    float cp_tun_val2;
    float cp_tun_int;
    // 批量通用滤镜载荷（GenFirst..Count-1 共用）
    float gp[16] = {};
    uint32_t gcol[2] = {0xFFFFFFFFu, 0xFFFFFFFFu};
    uint16_t gp_mask = 0;
    uint8_t gcol_mask = 0;
    // 6.533：「参数值」与「是否提供」拆开。以前把 −1 / −100 / −9999 直接当哨兵塞进参数位
    //   （cp_fade / cp_zoomfade / cp_zoomspeed），而 chart.cpp 的 push 段又会 `max(0,·)` 钳一遍，
    //   哨兵被抹成 0 ⇒ vfx 里所有 `cp_zoomfade < −0.5f / < −50.0f` 判定恒 false、缺省值永不生效
    //   （VHS vintage / DistortionDream2 / TV_Chromatical_VHS 三处死支）。
    //   现在哨兵只留在解析期做判定，运行期一律读掩码/标志。
    uint8_t has_fade = 0;        // 1 = 本条 props 里给了 filter_Fade
    uint8_t has_zoomfade = 0;    // 1 = 给了 filter_ZoomFade
    uint8_t has_zoomspeed = 0;   // 1 = 给了 filter_ZoomSpeed
    uint8_t has_aber = 0;        // 1 = 给了 filter_Aberration（TV_Chromatical_VHS 的 Parasite 槽）
    uint8_t cp_hole = 0;         // 1 = CameraFilterPack_Blur_Tilt_Shift_Hole（走 btsh_2 hole 支）
    uint8_t cp_vintage = 0;      // 1 = CameraFilterPack_TV_VHS 的 vintage 变体（原 -100 哨兵）
    uint8_t pad_m[3] = {};
    float cp_fly_zoom = 0.0f;
};

struct ScreenTileEvent {
    int64_t t_ns;
    int64_t duration_ns;
    float tile_x;
    float tile_y;
    EaseType ease;
    uint8_t pad[3];
    // 6.742：被条件槽收编 -> 不进时间轴（原版 scnGame.cs:1795-1819 把它从 effects 摘掉）
    bool manual_only = false;
};

struct HallOfMirrorsEvent {
    int64_t t_ns;
    uint8_t enabled;
    uint8_t pad[7];
    // 6.742：被条件槽收编 -> 不进时间轴（原版 scnGame.cs:1795-1819 把它从 effects 摘掉）
    bool manual_only = false;
};

// SetFrameRate（HORB0031）
// SRC: ffxSetFrameRatePlus.cs —— `enableCustomFrameRate = evnt.GetBool("enabled")`、
//      `frameRate = evnt.GetFloat("frameRate")`、`StartEffect → cam.SetCustomFrameRate(enable, frameRate)`；
// scrCamera.cs:587-616 —— 启用时把**相机 RT 的刷新**锁到 1/frameRate（`Time.time - lastCustomFPSUpdate >= 1/frameRate`
//      才 `Graphics.Blit(camRT → camQuad)`），也就是画面按 frameRate 更新，UI/HUD 仍按真实帧率走；
//      `enabled=false` 时把 camQuad 贴回 camRT，恢复满帧。
// 事件按时间生效、持续到下一个 SetFrameRate 事件（原版没有"自动恢复"）。
struct FpsEv {
    int64_t t_ns;
    uint8_t enabled;
    uint8_t pad[3];
    float fps;
};

// ---------- 2.9 事件补充（HORB0023） ----------

// 原版 CustomFloorIcon（scrFloor.floorIcon）：SetFloorIcon / Checkpoint 用。
// 只保留我们能画出来的那些，其余归到 FI_OTHER（画默认圆形点子）。
enum FloorIconId : uint8_t {
    FI_NONE = 0,
    FI_CHECKPOINT,
    FI_TWIRL,
    FI_SWIRL,
    FI_SPEED_UP,
    FI_DOUBLE_SPEED_UP,
    FI_SPEED_DOWN,
    FI_DOUBLE_SPEED_DOWN,
    FI_TWO_PLANETS,
    FI_THREE_PLANETS,
    FI_CAMERA,
    FI_PAUSE,
    FI_HOLD,
    FI_MULTITAP,
    FI_PORTAL,
    // 6.735：补 CustomFloorIcon 的四个 Hold 图标（CustomFloorIcon.cs:7-10）
    FI_HOLD_ARROW_SHORT,
    FI_HOLD_ARROW_LONG,
    FI_HOLD_RELEASE_SHORT,
    FI_HOLD_RELEASE_LONG,
    FI_OTHER,
};

// SetFloorIcon / Checkpoint：从该砖起换图标（原版 customFloorIcon，区间到下一个事件为止）
struct FloorIconEv {
    int32_t floor = 0;
    uint8_t icon = FI_NONE;
    uint8_t flipped = 0;
    uint8_t gray = 0;
    uint8_t pad = 0;
    float angle_deg = 0.0f;
};

// Multitap：这块砖要敲 taps 下
struct TapEv {
    int32_t floor = 0;
    uint8_t taps = 1;
    uint8_t pad[3]{};
};

// TileDimensions：从该砖起砖的长/宽倍率（原版 lengthMult / widthMult，区间延续）
struct DimSeg {
    int32_t first = 0;
    int32_t last = -1;
    float len = 1.0f;
    float wid = 1.0f;
};

// ScreenScroll：原版是屏幕空间的 UV 滚动（ScreenScroll.scrollOffset += scrollSpeed*dt），
// 单位是"屏幕每秒"，这里存成百分比/秒（原版 scroll/100 * pitch）。
struct ScrollEv {
    int64_t t_ns = 0;
    float x = 0.0f;
    float y = 0.0f;
    // 6.742：被条件槽收编 -> 不进时间轴（原版 scnGame.cs:1795-1819 把它从 effects 摘掉）
    bool manual_only = false;
};

// SetPlanetRotation：行星起始朝向（原版给 player 的 planet 设旋转角）
// HORB0077：SetPlanetRotation 原来的 PlanetRotEv（float rot_deg + relative）是**错解**——
// 该事件根本没有 rotation / relativeToPrev 字段（LevelEditorProperties: ease / easeParts /
// easePartBehavior）。真值是「行星沿砖行进的位移比例缓动」，状态逐砖存在 Tile::planet_ease*，
// 由 eval_autoplay 消费，所以这个结构已删除。

// Checkpoint：原版存档点（复活 + 闪白 + 图标）。自动播放里只做视觉。
struct CheckpointEv {
    int64_t t_ns = 0;
    int32_t floor = 0;
    int32_t tile_offset = 0;
    std::string event_tag;   // 6.740：可被 tag 重放（src → 本表下标）
    bool manual_only = false;
    int32_t origin_floor = -1;
};

// SetHitsound / SetHoldsound：从该砖起改击打音（gameSound 索引 + hitsound 索引 + 音量）
struct HitsoundEv {
    int64_t t_ns = 0;
    int32_t floor = 0;
    int16_t hitsound = -1;   // 原版 HitSound 枚举下标，-1 = 不改
    int16_t game_sound = -1;
    float volume = 1.0f;
    float hold_len = -1.0f;  // SetHoldsound 用：hold 时长（拍），-1 = 不是 hold 事件
};

// HORB0075：SetHoldsound 完整事件（SRC: ffxSetHoldsound.cs / scrConductor.cs:530-642）
struct HoldSoundEv {
    int64_t t_ns = 0;
    int32_t floor = 0;
    uint8_t start_sound = 0; // 0=Fuse, 1=None
    uint8_t loop_sound = 0;  // 0=Fuse, 1=None
    uint8_t end_sound = 0;   // 0=Fuse, 1=None
    uint8_t mid_sound = 2;   // 0=Fuse, 1=SingSing, 2=None
    uint8_t mid_type = 0;    // 0=Once, 1=Repeat
    uint8_t mid_rel = 1;     // 0=Start, 1=End
    uint8_t pad[2]{};
    float mid_delay_beats = 0.5f;
    float volume = 1.0f;
};

// PlaySound：在事件时间播放一个采样（hitsound 名或谱面目录里的自定义音频）
struct PlaySoundEv {
    int64_t t_ns = 0;
    std::string key;         // 自定义音频文件名（相对谱面目录），空 = 用内置 hitsound
    int16_t hitsound = -1;
    float volume = 0.5f;
    float pitch = 1.0f;
    int64_t offset_ns = 0;
    int64_t dur_ns = 0;
    std::string event_tag;   // 6.739：可被 tag 重放（src 指向本表下标）
    int32_t floor = -1;      // 6.742：见 SetTextEvent 的同名字段
    bool manual_only = false;
    int32_t origin_floor = -1;
};

// 可被 tag 触发的事件（SetConditionalEvents / SetInputEvent 手动执行时的动作）
// kind 决定 f[]/i[]/a/b 的含义，见 vfx.cpp 的 apply_tag_action。
enum TfxKind : uint8_t {
    TFX_NONE = 0,
    TFX_FLASH,
    TFX_SHAKE,
    TFX_BLOOM,
    TFX_FILTER,
    TFX_BGCOLOR,
    TFX_SCREENTILE,
    TFX_SCROLL,
    TFX_HALL,
    TFX_CAMERA,
    TFX_MOVETRACK,
    TFX_RECOLOR,
    TFX_SCALE_PLANETS,
    TFX_SCALE_RADIUS,
    TFX_TEXT,
    TFX_SOUND,
    TFX_MOVE_DECO,
    TFX_FPS,
    // 6.737：KillPlayer —— 原版只有在被 SetConditionalEvents 引用时才真的杀玩家
    //   （ffxKillPlayer.cs:16-28 先看 conditionalInfo 有没有置位，没置位就什么都不做）；
    //   所以它没有"到点必杀"的时间轴通道，只能被 tag 触发。
    TFX_KILL,
    // 6.738：状态型事件的手动重放（TaggedAction::src 回查 chart.*_events 整条源事件；
    //   TFX_TEXT 就是上面那个 SetText 的 kind，这里只新增 HUD / OBJ 两种）
    TFX_HUD,       // SetDefaultText（src → hud_text_events）
    TFX_OBJ,       // SetObject（src → set_object_events，目标表 set_obj_targets）
    TFX_INPUT,     // SetInputEvent（src → input_events；重放 = 立刻装上这条闸门）
    // 6.739：粒子两类（src → particle_set_events / particle_emit_events；
    //   重放 = 把该条事件的补间整体平移到触发时刻，叠进装饰的粒子求值表）
    TFX_PTW,       // SetParticle
    TFX_PEMIT,     // EmitParticle
    // 6.740：Checkpoint（ffxCheckpoint）—— 原版 StartEffect 有实质效果（checkpointNum 前进 + 复活 + 白闪），
    //   所以它必须能被 tag 重放；SetHitsound / SetHoldsound 的 StartEffect 是空的（效果在 Decode 里挂到砖上），
    //   重放空转，故不给它们开通道。
    TFX_CHECKPOINT,
};

struct TaggedAction {
    std::string tag;
    uint8_t kind = TFX_NONE;
    EaseType ease = EaseType::Linear;
    int64_t dur_ns = 0;
    float f[6] = {0, 0, 0, 0, 0, 0};
    uint32_t color = 0xFFFFFFFF;
    uint8_t i[6] = {0, 0, 0, 0, 0, 0};
    int32_t a = 0, b = 0;
    int32_t gap_length = 0;
    // 6.737：源事件在对应 chart.*_events 里的下标。只有带字符串/大载荷的事件
    //   （SetText / SetObject / SetDefaultText / SetParticle / EmitParticle / PlaySound …）
    //   用得上 —— TaggedAction 塞不进整条事件，手动触发时按这个下标回查源事件。
    int32_t src = -1;
    // 6.745：事件组件所在砖（floor_time_info 的 clamp 口径）。SetInputEvent 的 targetEventTag 捕获只作用于
    //   同砖效果（ffxSetInputEventPlus.cs:26-39 `foreach (plusEffect in floor.plusEffects)`）。
    int32_t floor = -1;
    int32_t origin_floor = -1;
    int64_t event_t_ns = 0;
    int64_t delay_ns = 0;
};

// KillPlayer（6.737）—— SRC: ffxKillPlayer.cs / LevelEditorProperties.json（KillPlayer 三项属性：
//   playAnimation:Bool 默认 true、failMessage:String、eventTag:String）。
//   注意：原版**没有**"到点必杀"的时间轴语义，StartEffect 里 `conditionalInfo` 全 false 时直接返回，
//   也就是说独立摆一条 KillPlayer 不会杀玩家，必须被 SetConditionalEvents 的某个判定槽引用。
struct KillEv {
    int64_t t_ns = 0;
    int32_t floor = 0;
    float angle_offset = 0.0f;
    std::string event_tag;
};

// SetConditionalEvents：按**踩到这块砖时的判定结果**跑别的 tag 事件（6.737 起由判定驱动）。
//   SRC: scnGame.cs:997-1010 —— 九个槽按固定顺序落盘（槽位 = ffxPlusBase.conditionalInfo 的下标）：
//     0 perfectTag / 1 earlyPerfectTag / 2 latePerfectTag / 3 veryEarlyTag / 4 veryLateTag /
//     5 tooEarlyTag / 6 tooLateTag / 7 lossTag / 8 onCheckpointTag
//   并且 1..6 槽各有兜底：early/late ← hitTag、veryEarly/veryLate ← barelyTag、tooEarly/tooLate ← missTag
//   （`NullIfEmptyConditionalTag() ?? ...`，即该槽为空就用兜底 tag）。兜底在读谱时已经解析进字段里。
//   自动播放恒 Perfect（scrPlanet.cs:889-905 hitMargin = Auto → IsPerfect）。
struct ConditionalEv {
    int64_t t_ns = 0;
    int32_t floor = 0;
    std::string perfect, early, late, very_early, very_late, too_early, too_late, loss, oncp;
    // 6.742：被这条条件事件收编的效果 tag 集合（(floor, tag)，用于把效果从时间轴摘掉）。
    //   原版：scnGame.cs:1068-1083 给每条 plus 效果置 conditionalInfo，再 :1795-1819 把置位的
    //   效果 `triggered = true` 且**不再** add 进 scrVfxPlus.effects —— 也就是"只由判定播放"。
};

// SetInputEvent：把某个按键动作映射到 tag 事件
struct InputEv {
    int64_t t_ns = 0;
    int32_t floor = 0;
    uint8_t target = 0;   // 原版 InputEventTarget（0=Any / 1=Action1 … 7=Right）
    uint8_t state = 0;    // 原版 InputEventState（0=Down / 1=Up）
    // 6.661：ignoreInput —— Down 事件吞掉这次击打（ffxSetInputEventPlus.cs:13/52，
    //   消费端 scrPlayer.cs:690-693 `if (isDown && ignoreInput) return false`）
    uint8_t ignore_input = 0;
    uint8_t pad1{};
    std::string tag;
    // 6.738：eventTag —— 让 SetInputEvent 能被 tag 手动重放（重放 = 立刻把这条闸门装上，
    //   之后按下对应 state/target 就派发它的 tag；ffxSetInputEventPlus 继承 ffxPlusBase）。
    std::string event_tag;
    // 6.742：被条件槽收编 → 时间轴的闸门不生效，只由判定槽装（scnGame.cs:1795-1819）
    bool manual_only = false;
    int32_t origin_floor = -1;
};

// SetDefaultText / SetText：HUD 文字（标题、congrats 等）
// SRC: ffxSetDefaultText.cs:105-154 —— 改写的是 scrUIController.txtLevelName（关卡名 Text）：
//   defaultTextColor → txtLevelName.color、defaultTextShadowColor → Shadow.effectColor、
//   levelTitlePosition → rectTransform.anchoredPosition 的**偏移**（相对原始位置的 Vector2，画布像素）、
//   levelTitleText → txtLevelName.text；congrats/perfect 只影响过关结算画面。
struct HudTextEv {
    int64_t t_ns = 0;
    int64_t dur_ns = 0;
    EaseType ease = EaseType::Linear;
    std::string title;
    uint32_t title_color = 0xFFFFFFFF;
    uint8_t has_title = 0;
    uint8_t has_color = 0;
    uint8_t pad[2]{};
    float pos_x = 0.0f, pos_y = 0.0f;
    uint8_t has_pos = 0;
    uint32_t shadow_color = 0x00000000;
    uint8_t has_shadow = 0;
    uint8_t pad2[3]{};
    std::string congrats_text;
    std::string perfect_text;
    uint8_t has_congrats = 0, has_perfect = 0;   // 键出现（原版 congratsTextUsed/perfectTextUsed）
    std::string event_tag;   // 6.738：tag 手动重放用
    int32_t floor = -1;      // 6.742：见 SetTextEvent 的同名字段
    bool manual_only = false;
    int32_t origin_floor = -1;
};

// ---- 粒子参数时间线（HORB0078：SetParticle / EmitParticle）----
// SRC: ffxSetParticlePlus.cs:104-241 —— 每个参数各自一条 DOTween（同名 tween 后到者 Kill 前者），
//      起点 = 事件时刻该参数的当前值，终点 = 事件里给的 to，时长 duration 拍、缓动 ease。
//      这里按字段各存一条补间，求值时顺序走一遍即可得到「上一段结束值」作为下一段起点。
struct ParticleTween {
    double t0 = 0.0;                 // 事件时刻（秒，无倒计时）
    double dur = 0.0;                // 补间时长（秒）
    uint8_t field = 0;               // 见 PartField
    EaseType ease = EaseType::Linear;
    float to = 0.0f;
};
enum PartField : uint8_t {
    PF_RATE = 0, PF_LIFE, PF_SIZE_LO, PF_SIZE_HI, PF_SOL0, PF_SOL1, PF_SPREAD,
    PF_VX_MEAN, PF_VX_HALF, PF_VY_MEAN, PF_VY_HALF,
    PF_MAX, PF_SIM, PF_ARC,
    PF_ROTOT_LO, PF_ROTOT_HI,
    PF_C_R, PF_C_G, PF_C_B, PF_C_A,
    PF_LIFE_LO, PF_LIFE_HI, PF_DRAG0, PF_DRAG1,
    PF_COUNT
};
// SRC: ffxSetParticlePlus.cs:113-127 —— targetMode 三态：Start 播放 / Stop 停止发射 / Clear 停止并清屏
struct ParticleMode {
    double t = 0.0;
    uint8_t mode = 0;                // 0 Start, 1 Stop, 2 Clear
};
// SRC: ffxEmitParticlePlus.cs:15-21 —— 立刻喷 count 颗（不等发射率）
struct ParticleBurst {
    double t = 0.0;
    int32_t count = 0;
};
// SRC: scrParticleDecoration.cs:187-189 + ev.GetMinMaxGradient —— colorOverLifetime 的 alpha/color 曲线
struct ParticleAlphaKey {
    float t = 0.0f, a = 1.0f;
};
struct ParticleColorKey {
    float t = 0.0f, r = 1.0f, g = 1.0f, b = 1.0f;
};
// SRC: SerializedMinMaxGradient.cs:54-71
//   0=Color, 1=Gradient, 2=TwoColors, 3=TwoGradients, 4=RandomColor
struct ParticleGradient {
    uint8_t mode = 0;
    uint8_t enabled = 0;
    uint32_t color1 = 0xFFFFFFFFu;
    uint32_t color2 = 0xFFFFFFFFu;
    std::vector<ParticleAlphaKey> a1, a2;
    std::vector<ParticleColorKey> c1, c2;
};

// SRC: scrDecoration.cs:619-645 (Decode) + scrObjectDecoration.cs:217-300 (Apply)
//   AddObject 的三类对象：Floor / Planet / PlayerBubble。事件字段名与源码 ev["..."] 一一对应。
//   枚举真值（6.488）：ObjectDecorationType { Floor=0, Planet=1, PlayerBubble=2 }。
//   颜色缺键时原版取 Color.clear（scrDecoration.cs:571-584），所以默认全 0，不是白。
struct ObjectFields {
    // ev["objectType"]（字符串枚举名）
    uint8_t type = 0;                 // 0 Floor 1 Planet 2 PlayerBubble 3 未知
    // ---- Planet ----
    uint8_t planet_color_type = 0;    // ev["planetColorType"]
    uint32_t planet_color = 0x00000000;      // ev["planetColor"]（缺键 = Color.clear）
    uint32_t planet_tail_color = 0x00000000; // ev["planetTailColor"]
    // ---- Floor ----
    uint8_t track_type = 0;           // ev["trackType"]：0 Normal / 1 Midspin（FloorDecorationType）
    float track_angle = 0.0f;         // ev["trackAngle"]
    uint32_t track_color = 0x00000000;        // ev["trackColor"]
    uint32_t track2_color = 0x00000000;       // ev["secondaryTrackColor"]
    uint8_t track_color_type = 0;     // ev["trackColorType"]（FloorDecorationColorType）
    float track_color_anim = 0.0f;    // ev["trackColorAnimDuration"]
    float track_opacity = 100.0f;     // ev["trackOpacity"] / 100
    uint8_t track_style = 0;          // ev["trackStyle"]（TrackStyle）
    uint8_t track_glow_en = 0;        // ev["trackGlowEnabled"]
    uint32_t track_glow_color = 0x00000000;   // ev["trackGlowColor"]（缺键 = Color.clear）
    uint8_t track_icon = 0;           // ev["trackIcon"]（CustomFloorIcon）
    float track_icon_angle = 0.0f;    // ev["trackIconAngle"]
    uint8_t track_icon_flipped = 0;   // ev["trackIconFlipped"]
    uint8_t track_red_swirl = 0;      // ev["trackRedSwirl"]
    uint8_t track_gray_set_speed = 0; // ev["trackGraySetSpeedIcon"]
    float track_ss_bpm = 0.0f;        // ev["trackSetSpeedIconBpm"]
    uint8_t track_icon_outline = 0;   // ev["trackIconOutlines"]
    // ---- PlayerBubble ----
    int16_t bubble_appear_start = 8;  // ev["bubbleAppearStartOffset"]
    int16_t bubble_appear_end = 2;    // ev["bubbleAppearEndOffset"]
    int16_t bubble_disappear = 4;     // ev["bubbleDisappearOffset"]
    int16_t bubble_spawn = 3;         // ev["bubbleSpawnOffset"]
    uint8_t sync_floor_depth = 0;     // ev["syncFloorDepth"]
};

struct Decoration {
    int32_t floor = 0;
    int32_t image_id = -1;
    std::string tag;
    uint8_t rel_to = 0;     // 0=Tile, 1=Camera, 2=Global, 3=RedPlanet, 4=BluePlanet, 5=CameraAspect
    uint8_t visible = 1;
    uint8_t blend_mode = 0; // 0=Alpha, 1=Additive/LinearDodge, 2=Screen, 3=Multiply, 4=Difference, 5=Overlay, 6=SoftLight
    uint8_t lock_rot = 0;
    uint8_t lock_scale = 0;
    uint8_t stick_to_floor = 0;
    uint8_t masking_type = 0;   // 0=None, 1=Mask, 2=VisibleInsideMask, 3=VisibleOutsideMask
    uint8_t use_mask_depth = 0; // 0=全深度生效, 1=仅 [mask_front_depth, mask_back_depth]
    // LevelEditorProperties.json schema default: maskingFrontDepth/BackDepth = -1（不是 0）。
    int32_t mask_front_depth = -1;
    int32_t mask_back_depth = -1;
    std::string mask_target_tag;
    float scale_mul = 1.0f;       // ev["scaleMultiplier"]（缺键 1；原版 trueScale=scaleMultiplier*textureScaleMultiplier）
    uint8_t sync_floor_depth = 0; // ev["syncFloorDepth"]（所有装饰读入；原版 SetDepth 跟随 parentFloor.floorRenderer）
    float pos_x = 0.0f, pos_y = 0.0f;
    float pivot_x = 0.0f, pivot_y = 0.0f;
    float crop_pivot_x = 0.0f, crop_pivot_y = 0.0f;
    float orig_w = 0.0f, orig_h = 0.0f;
    float rot_deg = 0.0f;
    float scale_x = 100.0f, scale_y = 100.0f;
    float tile_x = 1.0f, tile_y = 1.0f;
    float opacity = 100.0f;
    float parallax_x = 0.0f, parallax_y = 0.0f;
    float parallax_ox = 0.0f, parallax_oy = 0.0f;
    uint32_t color = 0xFFFFFFFF;
    int32_t depth = 0;
    // ---- 2.9：装饰类型（HORB0023）----
    //   0 = 图片（原有行为）、1 = 文字（AddText/SetText）、2 = 粒子（AddParticle/SetParticle/EmitParticle）
    uint8_t kind = 0;
    uint8_t text_align = 0;    // 0 左 1 中 2 右（事件 alignment）
    // 字体：事件 font -> FontName（scrTextDecoration.cs:64-77 nameToFont 七种）
    //   0 Default(RDString.fontData) 1 Arial 2 ComicSansMS 3 CourierNew 4 Georgia 5 Impact 6 TimesNewRoman
    uint8_t font_id = 0;
    uint8_t image_smoothing = 1; // 1=双线性(默认), 0=点采样(imageSmoothing=false)
    std::string text;          // 文字内容（UTF-8）
    // 字号 = prefab startingSize(=40) × fontData.fontScale；事件里没有字号键（scrTextDecoration.cs:50-56/64-77）
    float font_size = 40.0f;
    // SRC: scrDecoration.cs:619-645 —— AddObject 对象参数（kind==3 时有效）
    ObjectFields obj{};
    // 粒子参数（周期的持续发射）
    // 单位口径全按原版：SRC scrParticleDecoration.cs:157-178
    //   startSize = particleSize*0.01（世界单位=直径）、shape.radius = shapeRadius*tileSize、
    //   velocity = v*tileSize、simulationSpeed = 发/100；本渲染器 1 世界单位 = 1 个砖间距。
    float p_rate = 10.0f;      // 每秒发射数（schema default emissionRate=[10,10]）
    float p_rate_lo = 10.0f, p_rate_hi = 10.0f; // emissionRate 的随机区间
    // S3-6：缺键默认值取 LevelEditorProperties.json（LevelEvent.Decode 会把缺失键补成 schema default）：
    //   particleLifetime=[10,10]s、particleSize=[100,100]%（store 时 ×0.01 → 1.0 世界单位）、autoPlay=true。
    float p_life = 10.0f;      // 寿命（秒）
    float p_size = 100.0f;     // 初始直径（百分比；AddParticle.cpp store 时 ×0.01 转世界单位）
    float p_size_lo = 100.0f, p_size_hi = 100.0f; // particleSize 的随机区间（同单位；Unity MinMaxCurve 随机）
    float p_life_lo = 10.0f, p_life_hi = 10.0f;   // particleLifetime 的随机区间（秒）
    float p_size_end = 0.0f;   // 末态直径（仅诊断用；渲染改走 p_sol0/p_sol1）
    float p_vx = 0.0f, p_vy = 0.0f;         // 速度（世界单位/秒）
    float p_vx2 = 0.0f, p_vy2 = 0.0f;       // 速度随机半宽
    float p_gravity = 0.0f;
    float p_spread = 1.0f;     // 形状半径（世界单位）
    uint8_t p_shape = 0;       // 0 圆 1 矩形
    uint8_t p_auto = 1;        // autoPlay：schema default true（AddParticle.autoPlay）
    uint8_t p_arc_mode = 0;    // 0 Random/Loop/PingPong, 1 BurstSpread (连续 rateOverTime 沿 ang=0 发射)
    uint8_t pad4[1]{};
    uint32_t p_seed = 0;       // randomSeed（0=按装饰 floor 生成确定性种子，>0=固定种子）
    float p_start = 0.0f;      // 实际开始发射的时刻（秒）：由 SetParticle targetMode=Start 解析出
    // ---- HORB0078：粒子系统的完整参数（AddParticle 初值 + SetParticle 补间）----
    // SRC: scrParticleDecoration.cs:141-211
    float p_max = 1000.0f;     // maxParticles（Unity 存活上限，到顶后停发、死亡即补）
    float p_sol0 = 1.0f;       // sizeOverLifetime 曲线起点值（sizeOverLifetime[0]/100）
    float p_sol1 = 1.0f;       // sizeOverLifetime 曲线终点值（sizeOverLifetime[1]/100）
    float p_sim = 1.0f;        // simulationSpeed/100（原版 update 里 main.simulationSpeed = sim * pitch）
    float p_arc = 360.0f;      // shape.arc（度）
    float p_play_dur = 5.0f;   // main.duration（秒）——loop=false 时只发这么久
    uint8_t p_loop = 1;        // main.loop
    uint8_t p_sim_space = 0;   // 0=Local, 1=World
    int16_t p_tile_x = 1, p_tile_y = 1; // randomTextureTiling
    float p_srot_lo = 0.0f, p_srot_hi = 0.0f;   // startRotation (rad)
    float p_rotot_lo = 0.0f, p_rotot_hi = 0.0f; // rotationOverTime (rad/s)
    float p_drag0 = 0.0f, p_drag1 = 0.0f;       // velocityLimitOverLifetime / 100
    uint8_t hitbox_type = 0;          // 0=None, 1=Kill, 2=Event
    uint8_t hitbox_shape = 0;         // 0=Box, 1=Circle, 2=Capsule
    uint8_t hitbox_detect = 0;        // 0=Planet, 1=Decoration
    uint8_t hitbox_target_planet = 0; // 0=Any, 1=Center, 2=Orbiting
    uint8_t hitbox_trigger = 0;       // 0=Once, 1=PerTouch, 2=Repeat
    float hitbox_repeat_s = 1.0f;
    float hitbox_sx = 1.0f, hitbox_sy = 1.0f;
    float hitbox_ox = 0.0f, hitbox_oy = 0.0f;
    float hitbox_rot_deg = 0.0f;
    std::vector<std::string> hitbox_event_tags;
    std::vector<std::string> hitbox_deco_tags;
    std::vector<ParticleMode> p_modes;     // Start/Stop/Clear 时间线
    std::vector<ParticleBurst> p_bursts;   // EmitParticle 爆发
    std::vector<ParticleTween> p_twens;    // 参数补间
    ParticleGradient p_col_grad;
    ParticleGradient p_col_over_grad;
    struct ParticleShapeEv { double t = 0.0; uint8_t val = 0; };
    struct ParticleColEv { double t = 0.0; ParticleGradient grad; };
    struct ParticleColOverEv { double t = 0.0; ParticleGradient grad; };
    std::vector<ParticleShapeEv> p_shape_evs;
    std::vector<ParticleShapeEv> p_arcmode_evs;
    std::vector<ParticleShapeEv> p_lockrot_evs;
    std::vector<ParticleShapeEv> p_lockscale_evs;
    std::vector<ParticleColEv> p_col_evs;
    std::vector<ParticleColOverEv> p_colover_evs;
};

struct MoveDecoEvent {
    int64_t t_ns = 0;
    int64_t duration_ns = 0;
    std::string tag;
    int32_t image_id = -1;
    float pos_x = 0.0f, pos_y = 0.0f;
    float rot_deg = 0.0f;
    float scale_x = 100.0f, scale_y = 100.0f;
    float opacity = 100.0f;
    float parallax_x = 0.0f, parallax_y = 0.0f;
    float parallax_ox = 0.0f, parallax_oy = 0.0f;
    uint32_t color = 0xFFFFFFFF;
    int32_t depth = 0;
    uint8_t visible = 1;
    EaseType ease = EaseType::Linear;
    uint32_t mask = 0; // bitmask: 0=vis,1=px,2=py,3=rot,4=sx,5=sy,6=col,7=opac,8=depth,9=parx,10=pary,11=parox,12=paroy,13=img,14=maskType,15=useMaskDepth,16=maskFront,17=maskBack,18=pivotX,19=pivotY,20=relTo,21=maskTarget,22=cropPivX,23=cropPivY,24=origSize,25=imageSmoothing
    float pivot_x = 0.0f, pivot_y = 0.0f;
    float crop_pivot_x = 0.0f, crop_pivot_y = 0.0f;
    float orig_w = 0.0f, orig_h = 0.0f;
    // relativeTo（DecPlacementType）：0=Tile 1=Camera 2=Global 3=RedPlanet 4=BluePlanet 5=CameraAspect 6=LastPosition
    uint8_t rel_to = 6;
    uint8_t masking_type = 0;
    uint8_t use_mask_depth = 0;
    int32_t mask_front_depth = -1;
    int32_t mask_back_depth = -1;
    std::string mask_target_tag;
    uint8_t image_smoothing = 1;
    std::string event_tag;
    int32_t floor = -1;
    int32_t origin_floor = -1;
    bool manual_only = false;
};

struct ChartSettings {
    std::string song_filename;
    // settings.song / settings.artist（原版 LevelData.song / artist：关卡名与作者，HUD 谱名用）
    std::string song_title;
    std::string artist;
    std::string chart_dir;
    float song_volume = 1.0f;        // SongSettings.volume / 100 (default 100 -> 1.0)
    float song_pitch = 1.0f;         // SongSettings.pitch / 100 (default 100 -> 1.0, 含 speed_trial)
    float speed_trial = 1.0f;        // 6.728: 速通倍率 (GCS.currentSpeedTrial)
    float hitsound_volume = 1.0f;    // SongSettings.hitsoundVolume / 100 (default 100 -> 1.0)
    // 关卡默认击打音（LevelSettings.hitsound，LevelEditorProperties 默认 "Kick"）。
    //   SRC: scrConductor.cs:409 `hitSound = levelData.hitsound`；-1 = 谱面没写（按 Kick）。
    int16_t default_hitsound = -1;
    bool separate_countdown_time = true; // LevelSettings.separateCountdownTime (default true)
    double bpm = 100.0;
    double offset_ms = 0.0;
    int countdown_ticks = 4;
    int version = 15;
    // LevelData.cs:838-845: version < 15 => true; 否则读 settings["disableV15Features"]（缺键 false）。
    // 注意：默认构造保持 1（legacy），真实解析结束时由 chart.cpp 覆盖为计算值。
    uint8_t disable_v15_features = 1;
    CamRelativeTo cam_relative_to = CamRelativeTo::Player;
    bool legacy_cam_relative_to = false;
    bool legacy_flash = false;
    bool legacy_tween = false;
    double cam_pos_x = 0.0;
    double cam_pos_y = 0.0;
    double cam_rot = 0.0;
    double cam_zoom = 100.0;
    double beats_ahead = 32.0;
    double beats_behind = 0.0;
    uint32_t bg_color = 0xFF000000;
    uint32_t track_color = 0xFF7BBADE; // ABGR or RGBA handled by renderer
    uint32_t sec_track_color = 0xFFFFFFFF;
    TrackStyle track_style = TrackStyle::Standard;
    // 原版 tileSize = baseFloorDimensions.x*2（scrController.cs:379），Long 默认 ⇒ 1.5。
    // 粒子 startSize / shape.radius / shape.scale / velocity 全部乘这个值。
    float tile_size = 1.5f;
    uint8_t tile_shape = 1;          // 0=Short 1=Long 2=Custom
    float custom_floor_w = 0.75f;
    float custom_floor_h = 0.4125f;
    float base_floor_w = 0.75f;      // 6.721: Short=0.50, Long=0.75, Custom=custom_floor_w
    float base_floor_h = 0.4125f;    // 6.721: Short=0.413, Long=0.4125, Custom=custom_floor_h
    // 原版 TrackColorType + Glow/Blink/Switch 的时间参数（scrFloor.ColorFloor / Update）
    //   0 Single, 1 Stripes, 2 Glow, 3 Blink, 4 Switch, 5 Rainbow, 6 Volume
    uint8_t track_color_type = 0;
    uint8_t track_pulse_type = 0;      // 0 None, 1 Forward, 2 Backward
    // 6.692：缺键默认值以 LevelEditorProperties.json 为准 —— trackPulseLength 默认 10（:238-243）、
    //   trackColorAnimDuration 默认 2.0 秒（:223-228）。旧值 1.0/1.0 会让只写必要键的谱面
    //   （本仓库 temp\orb\* 全是）色波周期短 10 倍、换色补间快一倍。
    double track_pulse_len = 10.0;     // trackPulseLength（砖数，>=1）
    double track_anim_dur = 2.0;       // trackColorAnimDuration（秒，设置块尾部已除 pitch）
    // 7.x（6.492 同批）：默认值必须是 100，不是 0。
    //   原版 LevelData.trackGlowIntensity 缺键即 100（scnGame.cs:327 glowMult = /100f）；
    //   实证：temp\orb\base7.adofai 里根本没这个键，探针 dumpfloor 打出
    //   `topGlow ... col=1.000/1.000/1.000/0.800` ⇒ glowMult = 1.0 ⇒ 缺键 = 100。
    //   默认 0 的后果：只写了必要键的谱（本仓库 temp\orb\* 全是）整块砖面发光层全灭，
    //   表现为"我方砖面上方全黑、原版有一大圈白光晕"。
    double track_glow_intensity = 100.0; // trackGlowIntensity（0..100，缺键 100）
    // 原版 level settings 里的砖块出现/消失动画（scnGame L321-326）
    uint8_t track_animation = 0;           // TrackAnimationType
    uint8_t track_disappear_animation = 0; // TrackAnimationType2
    double track_beats_ahead = 3.0;        // trackBeatsAhead
    double track_beats_behind = 4.0;       // trackBeatsBehind
    // 原版 level settings 的 trackTexture / trackTextureScale（全局砖面贴图，可被
    // ChangeTrack 覆盖）。0 = 默认砖面。
    int32_t track_tex_index = 0;
    float track_tex_scale = 1.0f;
    // 原版默认背景（scnGame.cs L1949-1958）：没有自定义背景图时按 Overview 里的这几项生成。
    //   可见条件 = !has_bg_image && bgShowDefaultBGIfNoImage && (bgShowDefaultBGTile || showBGShape)
    //   tutorialBackground.tile.SetActive(bgShowDefaultBGTile)，SetTileColor(bgDefaultBGTileColor)
    //   tutorialBackground.SetShapeColor(bgDefaultBGShapeColor)，形状取 bgDefaultBGShapeType
    bool bg_show_default_if_no_image = true;
    bool bg_default_tile = true;
    uint32_t bg_default_tile_color = 0xFF211110;   // "101121" (LevelEditorProperties 默认)
    uint8_t bg_default_shape_type = 0;   // 0=Default, 1=SingleColor, 2=Disabled
    uint32_t bg_default_shape_color = 0xFFFFFFFF;
    bool bg_has_image = false;           // settings.bgImage 非空
    // SRC: LevelData.cs:325 / scnGame.cs:1596,1846,1886 / scrVfxPlus.cs:238-252
    std::string bg_video;
    bool loop_video = false;
    double vid_offset_ms = 0.0;
    // settings.bgImage 的贴图 id（chart.image_names 下标）；bg_has_image 仍保留给旧逻辑
    int32_t bg_image_id = -1;
    uint32_t bg_image_color = 0xFFFFFFFF;   // settings.bgImageColor（LevelData.cs:278）
    // SRC: scrCustomBackgroundSprite.cs:214 `displayedSprite.material.SetPointSamplingVariant(!smoothing)`
    //   ⇒ imageSmoothing = false 时用点采样变体；缺键默认 true（编辑器面板默认「开启」）。
    uint8_t bg_image_smoothing = 1;
    // 设置级的四项（scnGame.cs:1912 一次性传给 SetCustomBG 的实参）：
    //   bgTiling/bgLooping/bgFitScreen(=mode!=Unscaled)/scalingRatio/bgLockRot/bgSmoothing。
    //   以前这四个位置在 vfx.cpp 里被硬编码成 mode=0/lock=1/scale=1，等于设置面板不生效。
    uint8_t bg_display_mode_set = 0;   // 0 FitToScreen 1 Unscaled 2 Tiled（BgDisplayMode.cs）
    // 6.692：LevelEditorProperties.json:4926-4928 / :4916-4918 —— 两个键的 schema 默认都是 false
    uint8_t bg_loop_set = 0;           // loopBG，缺键 false
    uint8_t bg_lock_rot_set = 0;       // lockRot，缺键 false
    float bg_scaling_set = 1.0f;       // scalingRatio / 100
    float bg_parallax_x = 100.0f, bg_parallax_y = 100.0f;  // LevelData.cs:280 backgroundSettings["parallax"]
    // SRC: LevelData.cs:337-338 miscSettings["defaultTextColor"/"defaultTextShadowColor"]
    //   截图真值：默认 ffffff / 00000050（阴影色带 alpha 0x50）
    uint32_t hud_text_color = 0xFFFFFFFF;
    uint32_t hud_text_shadow = 0x50000000;
    // S4-8：miscSettings["congratsText"/"perfectText"] 原样透传（scnGame.cs:1564-1565 直接 as string，
    //   不走 GetStringLocalized）；空串时结算页退到 RDString 的 status.congratulations / status.allPurePerfect。
    std::string congrats_text;
    std::string perfect_text;
    // SRC: LevelData.cs:222 trackSettings.GetNullableColor("trackShadowColor") → scrFloor.cs:1652
    //   `if (customShadowColor.HasValue) value4 = customShadowColor.Value` 覆盖 _ShadowColor。
    //   可空：缺键时按风格默认（Standard 黑 0.45 / Neon 白 0.35 / Basic·Minimal 透明）。
    uint32_t track_shadow_color = 0x00000000;  // ABGR
    uint8_t has_track_shadow_color = 0;
    // SRC: LevelData.cs:327 miscSettings.GetBool("floorIconOutlines") → scrFloor.cs:1050
    uint8_t floor_icon_outlines = 0;
    // SRC: ADOFAI/LevelData.cs:314 `pulseCamOnLandingFloor => cameraSettings["pulseOnFloor"]`
    // SRC: scrCamera.cs:446-464 Pulse()：每次落砖 fromsize=5.0-pulsemagnitude、tosize=5.0、1 s 回弹。
    // 真值：BURN_probe/rottrace.csv 实测 pulsemagnitude=0.100（C# 字段初值 0.2，prefab 序列化为 0.1）。
    // 6.692：LevelEditorProperties.json:4985-4987 默认 true（旧值 false 让缺键谱整段没有落砖脉冲）
    bool cam_pulse_on_floor = true;
    double cam_pulse_mag = 0.1;
    // HORB0077：MiscSettings 的行星位移缓动初值
    // SRC: ADOFAI/LevelData.cs:331-335（miscSettings["planetEase"/"planetEaseParts"/"planetEasePartBehavior"]）
    //      scnGame.cs:304-306 取作 levelData.planetEase 等，作为每砖 planetEase 的初值。
    EaseType planet_ease = EaseType::Linear;
    int32_t planet_ease_parts = 1;
    uint8_t planet_ease_behavior = 0;   // 0 = Mirror, 1 = Repeat
    // 6.692：LevelEditorProperties.json:5037-5040 默认 true —— 缺键时行星/装饰要贴住被 MoveTrack
    //   推走的砖（旧值 0 = 不贴，缺键谱上整段行星不跟砖）
    uint8_t stick_to_floors = 1;        // LevelData.cs:329 miscSettings.GetBool("stickToFloors")
};

// 原版 AnimateTrack（以及 level settings 的同名项）驱动的砖块出现/消失动画。
// 原版实现：ffxChangeTrack 给该砖挂 ffxFloorAppearPlus / ffxFloorDisappearPlus，
// 状态从事件所在砖一直延续到下一个 AnimateTrack 之前，所以这里按"区间"存。
//   type_appear（TrackAnimationType）：0 None 1 Assemble 2 Assemble_Far 3 Extend
//                                      4 Grow 5 Grow_Spin 6 Fade 7 Drop 8 Rise
//   type_disp  （TrackAnimationType2）：0 None 1 Scatter 2 Scatter_Far 3 Retract
//                                      4 Shrink 5 Shrink_Spin 6 Fade
struct AnimSeg {
    int32_t first = 0;      // 起始砖下标（含）
    int32_t last = -1;      // 结束砖下标（含）
    // 事件处那一拍的长度（ns）。原版 tilesAhead = beatsAhead * (speed/speed_ev)，
    // 再乘本砖的拍长，正好化简成 beatsAhead * 事件拍长，与逐砖速度无关。
    int64_t beat_ev_ns = 0;
    float beats_ahead = 3.0f;
    float beats_behind = 4.0f;
    uint8_t type_appear = 0;
    uint8_t type_disp = 0;
    uint8_t pad[2]{};
};

struct SetTextEvent {
    int64_t t_ns;
    std::string tag;
    std::string text;
    // 6.738：eventTag —— 让 SetText 能被 tag 手动重放（原版 ffxSetTextPlus 继承 ffxPlusBase，
    //   同样吃 eventTag / RepeatEvents / 条件事件槽）。
    std::string event_tag;
    // 6.742：所在砖 seqID + "被条件槽收编"标记。原版 scnGame.cs:1790-1819 把 conditionalInfo
    //   置位的效果从 scrVfxPlus.effects 里摘掉（triggered=true，不进时间轴），只由判定播放；
    //   我们过去只在时间轴播、判定时再播一遍 = 双发。manual_only 为真时时间轴通道跳过。
    int32_t floor = -1;
    bool manual_only = false;
    int32_t origin_floor = -1;
};

// SRC: ffxSetObjectPlus.cs:238-283（Decode）+ :104-236（StartEffect）
//   SetObject = 对 tag 命中的 scrObjectDecoration 逐字段改写。原版 `*Used` 全部来自
//   `!evnt.disabled[key]`，而 JSON 里被禁用的属性根本不会写出来 ⇒ **有键即生效**，
//   本结构用 has_* 表达同一语义。
//   duration 单位是"拍"：Decode 里 `duration = evnt.GetFloat("duration") * crotchet`；
//   除 trackStyle / trackIcon / trackIconFlipped / trackRedSwirl / trackGraySetSpeedIcon /
//   trackGlowEnabled / trackIconOutlines 是**瞬设**外，其余字段都是 DOTween 补间（时长/缓动同上）。
struct SetObjectEv {
    int64_t t_ns = 0;
    int64_t dur_ns = 0;
    EaseType ease = EaseType::Linear;
    std::string tag;
    // ---- Planet（ffxSetObjectPlus.cs:116-139）----
    uint32_t planet_color = 0x00000000u;      uint8_t has_planet_color = 0;
    uint32_t planet_tail_color = 0x00000000u; uint8_t has_planet_tail_color = 0;
    // ---- Floor（ffxSetObjectPlus.cs:140-233）----
    float track_angle = 0.0f;        uint8_t has_track_angle = 0;
    uint8_t track_color_type = 0;    uint8_t has_track_color_type = 0;
    uint32_t track_color = 0x00000000u;       uint8_t has_track_color = 0;
    uint32_t sec_track_color = 0x00000000u;   uint8_t has_sec_track_color = 0;
    float track_color_anim = 1.0f;   uint8_t has_track_color_anim = 0;
    float track_opacity = 1.0f;      uint8_t has_track_opacity = 0;   // 已 /100
    uint8_t track_style = 0;         uint8_t has_track_style = 0;
    uint8_t track_icon = 0;          uint8_t has_track_icon = 0;
    float track_icon_angle = 0.0f;   uint8_t has_track_icon_angle = 0;
    uint8_t track_icon_flipped = 0;  uint8_t has_track_icon_flipped = 0;
    uint8_t track_red_swirl = 0;     uint8_t has_track_red_swirl = 0;
    uint8_t track_gray_ss = 0;       uint8_t has_track_gray_ss = 0;
    uint8_t track_glow_enabled = 0;  uint8_t has_track_glow_enabled = 0;
    uint32_t track_glow_color = 0x00000000u;  uint8_t has_track_glow_color = 0;
    uint8_t track_icon_outlines = 0; uint8_t has_track_icon_outlines = 0;
    uint8_t sync_floor_depth = 0;    uint8_t has_sync_floor_depth = 0;
    // 6.738：eventTag —— tag 手动重放用（原版 ffxSetObjectPlus 继承 ffxPlusBase）
    std::string event_tag;
    int32_t floor = -1;          // 6.742：见 SetTextEvent 的同名字段
    bool manual_only = false;
    int32_t origin_floor = -1;
};

// 6.739：SetParticle / EmitParticle 的"逐事件副本"。
//   为什么需要：这两类事件在读谱时就把补间表烘进了 Decoration::p_twens / p_modes / p_bursts，
//   chart 里没有留下"每条事件一条记录"，于是 tag 手动重放无从下手。这里按事件保留一份同构表
//   （t0 是事件时刻；手动触发时整体平移到触发时刻），由 chart_events.cpp 的同一个生成函数产出，
//   保证"烘焙表"与"事件副本"不会各写一套算法。
struct ParticleSetEv {
    std::string tag;
    std::string event_tag;
    int64_t t_ns = 0;      // 事件时刻（= twens 里的 t0 来源）
    int64_t dur_ns = 0;    // 事件 duration（拍 → ns）
    uint8_t has_mode = 0;
    uint8_t mode = 0;      // 0 Start / 1 Stop / 2 Clear
    uint8_t has_shape = 0, shape = 0;
    uint8_t has_arcmode = 0, arc_mode = 0;
    uint8_t has_lockrot = 0, lock_rot = 0;
    uint8_t has_lockscale = 0, lock_scale = 0;
    uint8_t has_col = 0;
    uint8_t has_col_over = 0;
    ParticleGradient col_grad;
    ParticleGradient col_over_grad;
    std::vector<ParticleTween> twens;
    int32_t floor = -1;    // 6.742：见 SetTextEvent 的同名字段
    bool manual_only = false;
    int32_t origin_floor = -1;
};

struct ParticleEmitEv {
    std::string tag;
    std::string event_tag;
    int64_t t_ns = 0;
    int32_t count = 0;
    int32_t floor = -1;
    bool manual_only = false;
    int32_t origin_floor = -1;
};

struct Chart {
    // 每 256 块砖的包围盒（只含砖心坐标），用于渲染时整块跳过屏幕外区段
    struct TileBlock { float minx, miny, maxx, maxy; };
    static constexpr size_t TILE_BLOCK_SHIFT = 8;
    std::vector<TileBlock> tile_blocks;
    // 每 4096 块砖的二级包围盒：每帧只测 1/16 的块，避免全谱逐块扫描
    static constexpr size_t TILE_BLOCK2_SHIFT = 12;
    std::vector<TileBlock> tile_blocks2;
    // 全谱包围盒与砖密度（build_tile_blocks 填充）
    float bbox_minx = 0.0f, bbox_miny = 0.0f, bbox_maxx = 0.0f, bbox_maxy = 0.0f;
    double tile_density = 1.0;

    ChartSettings settings;
    std::vector<Tile> tiles;
    std::vector<CameraEvent> camera_events;
    std::vector<FlashEvent> flash_events;
    std::vector<ShakeEvent> shake_events;
    std::vector<BgColorEvent> bg_color_events;
    std::vector<BloomEvent> bloom_events;
    std::vector<ScalePlanetEvent> scale_planet_events;
    std::vector<ScaleRadiusEvent> scale_radius_events;
    std::vector<MoveTrackEvent> move_track_events;
    std::vector<RecolorTrackEvent> recolor_track_events;
    std::vector<ColorSeg> color_segs;
    // ChangeTrack 里出现过的自定义砖面贴图（去重，相对谱面目录），ColorSeg::tex_index 索引它
    std::vector<std::string> track_textures;
    std::vector<FilterEvent> filter_events;
    bool has_bg_filters = false;
    struct DecoFilterEvent {
        std::string tag;
        FilterEvent ev;
    };
    std::vector<DecoFilterEvent> deco_filter_events;
    struct ManualFilterEntry {
        uint8_t target_type = 0;
        std::string deco_tag;
        FilterEvent ev;
    };
    std::vector<ManualFilterEntry> manual_filter_events;
    std::vector<RecolorTrackEvent> manual_recolor_events;
    std::vector<ScreenTileEvent> screen_tile_events;
    std::vector<HallOfMirrorsEvent> hall_of_mirrors_events;
    std::vector<FpsEv> fps_events;   // HORB0031：SetFrameRate，按 t_ns 升序

    struct FpsState {
        bool enabled = false;
        double fps = 0.0;        // enabled==true && fps==0.0 表示永久定格（1/0=+Inf，scrCamera.cs:610）
        int32_t event_idx = -1;  // 触发事件序号，换条事件时即使同 fps 也须刷一帧新画面
    };

    // 当前时刻生效的 SetFrameRate 状态。二分最后一个 t_ns <= t 的事件。
    FpsState frame_rate_state_ns(int64_t t_ns) const {
        if (fps_events.empty()) return {};
        size_t lo = 0, hi = fps_events.size();
        while (lo < hi) {
            const size_t mid = (lo + hi) / 2;
            if (fps_events[mid].t_ns <= t_ns) lo = mid + 1;
            else hi = mid;
        }
        if (lo == 0) return {};
        const FpsEv& e = fps_events[lo - 1];
        return {e.enabled != 0, (e.fps > 0.0f) ? static_cast<double>(e.fps) : 0.0, static_cast<int32_t>(lo - 1)};
    }

    // 当前时刻生效的画面帧率上限（0 = 不限）。
    double frame_rate_limit_ns(int64_t t_ns) const {
        const FpsState st = frame_rate_state_ns(t_ns);
        return (st.enabled && st.fps > 0.0) ? st.fps : 0.0;
    }
    std::vector<std::string> image_names;
    std::vector<Decoration> decorations;
    std::vector<MoveDecoEvent> move_deco_events;
    std::vector<SetTextEvent> set_text_events;
    std::vector<SetObjectEv> set_object_events;   // SetObject（ffxSetObjectPlus）
    // 砖块出现/消失动画区间（空 = 全谱没有动画，渲染走常驻砖实例缓存）
    std::vector<AnimSeg> anim_segs;
    // ---- 2.9 事件（HORB0023）----
    std::vector<FloorIconEv> floor_icons;     // SetFloorIcon / Checkpoint
    std::vector<TapEv> taps;                  // Multitap
    std::vector<float> uv2off;                // 6.483: 逐砖 _UV2Offset，2*N（z,w）
    std::vector<DimSeg> dim_segs;             // TileDimensions
    std::vector<ScrollEv> scroll_events;      // ScreenScroll
    std::vector<CheckpointEv> checkpoints;    // Checkpoint
    std::vector<HitsoundEv> hitsound_events;  // SetHitsound
    std::vector<HoldSoundEv> holdsound_events; // HORB0075: SetHoldsound
    std::vector<PlaySoundEv> play_sound_events;  // PlaySound
    std::vector<KillEv> kill_events;             // 6.737：KillPlayer（只被 tag 触发，见 KillEv 注释）
    // 6.739：粒子的逐事件副本（手动重放用；烘焙表仍在 Decoration::p_* 里，这里不改任何渲染路径）
    std::vector<ParticleSetEv> particle_set_events;
    std::vector<ParticleEmitEv> particle_emit_events;
    std::vector<TaggedAction> tagged_actions; // 所有带 eventTag 的可重放事件
    std::vector<ConditionalEv> cond_events;   // SetConditionalEvents
    // 6.737：floor → cond_events 下标（按 floor 升序，同一 floor 多条时取最后一条，与原版
    //   `dictionary2.Add` 对同 floor 重复会抛异常不同 —— 这里按"后面的生效"处理）。
    // 6.742：(floor, tag) —— 被 SetConditionalEvents 某个槽收编的效果 tag。这些效果原版**不进时间轴**
    //   （scnGame.cs:1795-1819），只由判定槽播放；查表用二分（已排序、去重）。
    std::vector<std::pair<int32_t, std::string>> cond_owned;
    bool cond_owns(int32_t floor, const std::string& tag) const {
        if (cond_owned.empty()) return false;
        auto it = std::lower_bound(cond_owned.begin(), cond_owned.end(),
                                   std::make_pair(floor, tag),
                                   [](const std::pair<int32_t, std::string>& a,
                                      const std::pair<int32_t, std::string>& b) {
                                       return a.first < b.first || (a.first == b.first && a.second < b.second);
                                   });
        return it != cond_owned.end() && it->first == floor && it->second == tag;
    }
    // 6.745：SetInputEvent 捕获表 —— (组件砖 floor, targetEventTag 整串)。原版 ffxSetInputEventPlus.PrepVfx
    //   （:26-39）扫 `floor.plusEffects`：eventTag 非空且 `eventTag.Split(" ").Contains(targetEventTag)` 的
    //   同砖效果被塞进 inputEvents 并置 triggered=true / runManually=true ⇒ **不进时间轴**（scnGame.cs:1812），
    //   只在按键时由 HitInputEvent 触发（scrPlayer.cs:685-688）。判定只按整串比对 eventTag 的 token，
    //   不切 targetEventTag 本身（`"a b".Split(" ").Contains("a b")` 为假）。已排序、去重。
    std::vector<std::pair<int32_t, std::string>> input_captures;
    bool input_captured_by(int32_t comp_floor, const std::string& ev_tag) const {
        if (input_captures.empty() || ev_tag.empty()) return false;
        if (!tiles.empty()) {
            if (comp_floor < 0) comp_floor = 0;
            else if (static_cast<size_t>(comp_floor) >= tiles.size()) comp_floor = static_cast<int32_t>(tiles.size()) - 1;
        }
        const auto cmp = [](const std::pair<int32_t, std::string>& a, const std::pair<int32_t, std::string>& b) {
            return a.first < b.first || (a.first == b.first && a.second < b.second);
        };
        size_t p = 0;
        while (true) {
            const size_t sp = ev_tag.find(' ', p);
            const std::string tok = (sp == std::string::npos) ? ev_tag.substr(p) : ev_tag.substr(p, sp - p);
            if (!tok.empty()) {
                auto it = std::lower_bound(input_captures.begin(), input_captures.end(),
                                           std::make_pair(comp_floor, tok), cmp);
                if (it != input_captures.end() && it->first == comp_floor && it->second == tok) return true;
            }
            if (sp == std::string::npos) break;
            p = sp + 1;
        }
        return false;
    }
    // 时间轴摘除谓词（6.745 / 6.757）：条件槽收编 ∨ SetInputEvent 捕获 ∨ HitboxEventTag 绑定
    std::vector<std::string> hitbox_owned_tags;
    bool hitbox_owns(const std::string& ev_tag) const {
        if (hitbox_owned_tags.empty() || ev_tag.empty()) return false;
        size_t i = 0;
        while (i < ev_tag.size()) {
            while (i < ev_tag.size() && ev_tag[i] == ' ') ++i;
            size_t j = i;
            while (j < ev_tag.size() && ev_tag[j] != ' ') ++j;
            if (j > i && std::binary_search(hitbox_owned_tags.begin(), hitbox_owned_tags.end(),
                                            ev_tag.substr(i, j - i))) {
                return true;
            }
            i = j;
        }
        return false;
    }
    bool event_manual(int32_t comp_floor, int32_t origin_floor, const std::string& tag) const {
        return cond_owns(origin_floor, tag) || input_captured_by(comp_floor, tag) || hitbox_owns(tag);
    }
    std::vector<std::pair<int32_t, int32_t>> cond_floor_index;
    // 落到某块砖时生效的条件事件下标；-1 = 该砖没有条件事件（调用方沿用上一次的 sticky 值，
    //   见 scrPlanet.cs:1417-1426 —— 死亡/回退时也是往前找最近一条带 hasConditionalChange 的砖）。
    int32_t cond_index_at_floor(int32_t f) const {
        auto it = std::lower_bound(cond_floor_index.begin(), cond_floor_index.end(), f,
                                   [](const std::pair<int32_t, int32_t>& a, int32_t v) { return a.first < v; });
        if (it != cond_floor_index.end() && it->first == f) return it->second;
        return -1;
    }
    std::vector<InputEv> input_events;        // SetInputEvent
    std::vector<HudTextEv> hud_text_events;   // SetDefaultText
    // 6.735：Hide.hideJudgment 是**状态延续**，不是单砖效果。
    //   SRC: scnGame.cs:598-631 —— 逐砖沿事件序列维护 `hideJudgment`，每块砖写 floor.hideJudgment；
    //   从该砖起持续生效，直到下一条 Hide 把它改回 false（与 hideTileIcon 同口径）。
    //   下标 = 砖号（0..N），值 1 = 该砖隐藏判定文字。
    std::vector<uint8_t> hide_judge_state;
    std::vector<int32_t> mp_change_floors;    // 发生 MultiPlanet 2<->3 切换的砖下标（PlanetDummy/Line/爆炸）
    bool has_planet_hitboxes = false;         // 存在 HitboxDetectTarget.Planet 的装饰碰撞体
    bool has_deco_hitboxes = false;           // 存在 HitboxDetectTarget.Decoration 的装饰碰撞体
    // 6.757：AutoPlayTiles（bit0=auto, bit1=isSafe, bit2=showStatusText）与 Multitap（每砖敲击次数）
    //   无对应事件时向量为空（不占用额外内存，且不改 Tile 112B 大小）。
    std::vector<uint8_t> tile_auto_flags;
    bool has_safety_tiles = false;
    uint8_t tile_auto_flag(size_t i) const {
        return (i < tile_auto_flags.size()) ? tile_auto_flags[i] : 0u;
    }
    std::vector<int32_t> tile_taps;
    int32_t tile_taps_needed(size_t i) const {
        return (i < tile_taps.size()) ? tile_taps[i] : 1;
    }
    struct FreeRoamCell {
        float x = 0.0f, y = 0.0f;
        int32_t gx = 0, gy = 0;
        uint8_t removed = 0;
        uint8_t is_swirl = 0;
        uint8_t is_warning = 0;
        uint8_t pad = 0;
    };
    struct FreeRoamRegion {
        int32_t floor = 0;
        int32_t width = 4;
        int32_t height = 4;
        int32_t off_x = 0;
        int32_t off_y = 0;
        int32_t start_gx = -1;
        int32_t start_gy = -1;
        float step = 1.0f;
        double duration_beats = 16.0;
        double out_time = 4.0;
        EaseType out_ease = EaseType::InOutSine;
        uint8_t out_cam = 1;
        int64_t enter_ns = 0;
        int64_t exit_start_ns = 0;
        int64_t exit_move_dur_ns = 0;
        int64_t exit_end_ns = 0;
        double end_x = 0.0;
        double end_y = 0.0;
        std::vector<FreeRoamCell> cells;
    };
    std::vector<FreeRoamRegion> freeroam_regions;
    std::vector<int32_t> tile_freeroam_region;
    int32_t freeroam_region_for(size_t i) const {
        return (i < tile_freeroam_region.size()) ? tile_freeroam_region[i] : -1;
    }
    int64_t countdown_ns = 0;
    int64_t total_duration_ns = 0;
    double parse_ms = 0.0;
    // HUD 谱名的兜底：.adofai 文件名（不含目录与扩展名）。settings.song 为空、
    // 或清洗后没有任何 ASCII 字母数字（纯 CJK/韩文歌名，hud_font 画不出来）时用它。
    std::string file_stem;

    // 可玩（可判定）砖数 = 全部砖（6.305 起不再补"终点砖"，tiles 就是 angleData 的 N 块，
    // 每块都要踩、都要发声；原版多出来的那一块是**起始砖/pad**，目前还没复刻，见台账 6.305）。
    size_t playable() const { return tiles.size(); }
};

// 解析 .adofai（O(N)），结果写入 out。无磁盘缓存，每次启动现场解析。
// speed_trial_override > 0 时覆盖 EngineConfig::get().speed_trial（单测用）。
bool load_or_build_chart(const std::string& adofai_path, Chart& out, double speed_trial_override = 0.0);

// 重新计算 chart.tile_blocks（加载后调用）
void build_tile_blocks(Chart& c);

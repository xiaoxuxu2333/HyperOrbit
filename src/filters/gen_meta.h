#pragma once
// src\filters\gen_meta.h —— Gen*（生成类滤镜：CameraFilterPack_Distortion_* / Gradients 等）
//   的元数据表。6.559 从 vfx.cpp 原样搬出：`.ctor` 缺省参数、时间口径、贴图槽。
//   表序 = FilterType 里 GenFirst 起的顺序，改动会错位，勿插队。
#include <cstdint>

namespace ho::filters {

enum class GenTimeMode : uint8_t {
    None = 0,
    LifeFrom1Wrap100,   // TimeX = 1.0 + sum(dt); if (TimeX > 100) TimeX = 0;
    LifeFrom0Wrap100,   // TimeX = sum(dt); if (TimeX > 100) TimeX = 0;
    LifeFrom1,          // TimeX = 1.0 + sum(dt);
    LifeFrom0,          // TimeX = sum(dt);
    ScaledP0Wrap100,    // TimeX = 1.0 + sum(dt * p[0]); if (TimeX > 100) TimeX = 0;
    ScaledP3Wrap100,    // TimeX = 1.0 + sum(dt * p[3]); if (TimeX > 100) TimeX = 0;
};

struct GenFilterMeta {
    float def_p[16] = {};
    uint32_t def_col[2] = {0xFFFFFFFFu, 0xFFFFFFFFu};
    GenTimeMode time_mode = GenTimeMode::None;
    uint16_t tex_id = 0;
};

static constexpr GenFilterMeta kGenMeta[] = {
    {}, // GenFirst (placeholder)
    // SRC: CameraFilterPack_Distortion_Aspiration (.ctor: Value=0.8, PosX=0.5, PosY=0.5, Value4=1)
    {{0.8f, 0.5f, 0.5f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Distortion_BlackHole (.ctor: PositionX=0, PositionY=0, Size=0.05, Distortion=30)
    {{0.0f, 0.0f, 0.05f, 30.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Distortion_Water_Drop (.ctor: CenterX=0, CenterY=0, WaveIntensity=1, NumberOfWaves=5)
    {{0.0f, 0.0f, 1.0f, 5.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Vision_Aura (.ctor: Twist=1, PosX=0.5, PosY=0.5, Speed=1, Color=(0.16,0.57,0.19,1))
    //   6.533：IL `ldc.r4 @0x1B94A=0.16 / @0x1B94F=0.57 / @0x1B954=0.19` + `newobj Color @0x1B95E` ⇒ 0x299130FF
    {{1.0f, 0.5f, 0.5f, 1.0f}, {0x299130FFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Vision_AuraDistortion (.ctor: Twist=1, PosX=0.5, PosY=0.5, Speed=1, Color=(0.16,0.57,0.19,1))
    //   6.533：`newobj Color @0x1BB36`（同色）⇒ 0x299130FF
    {{1.0f, 0.5f, 0.5f, 1.0f}, {0x299130FFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Vision_Crystal (.ctor: Value=1, X=1, Y=1, Value4=1)
    {{1.0f, 1.0f, 1.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Vision_Drost (.ctor: Intensity=0.4, Speed=1, Value3=1, Value4=1)
    {{0.4f, 1.0f, 1.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Vision_Plasma (.ctor: Value=0.6, Value2=0.2, Intensity=15, Value4=1)
    {{0.6f, 0.2f, 15.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Vision_Warp (.ctor: Value=0.6, Value2=0.6, Value3=1, Value4=1)
    {{0.6f, 0.6f, 1.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Vision_Warp2 (.ctor: Value=0.5, Value2=0.2, Intensity=1, Value4=1)
    {{0.5f, 0.2f, 1.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_AAA_SuperHexagon (.ctor: HexaSize=2.5, _BorderSize=1, _AlphaHexa=1, _SpotSize=2.5, Radius=0.25,
    //   _BorderColor=(0.75,0.75,1,1), _HexaColor=(0,0.5,1,1))
    //   6.533：`newobj Color @0x41A6` ⇒ 0xBFBFFFFF、`newobj Color @0x41C5` ⇒ 0x0080FFFF（原兜底白）
    {{2.5f, 1.0f, 1.0f, 2.5f, 0.25f, 0.0f, 0.0f, 0.0f}, {0xFFBFBFFFu, 0xFF0080FFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Special_Bubble (.ctor: X=0.5, Y=0.5, Rate=1, Value4=1)
    {{0.5f, 0.5f, 1.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Retro_Loading (.ctor: Speed=1)
    {{1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Atmosphere_Snow_8bits (.ctor: Threshold=1, Size=64, DirectionX=0, Fade=1)
    {{1.0f, 64.0f, 0.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Oculus_NightVision1 (.ctor: Distortion=1, Vignette=1.3, Linecount=90)
    {{1.0f, 1.3f, 90.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Oculus_NightVision2 (.ctor: FadeFX=1)
    {{1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Oculus_NightVision3 (.ctor: Greenness=1)
    {{1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Oculus_NightVision5 (.ctor: FadeFX=1, _Size=0.37, _Smooth=0.15, _Dist=0.285)
    {{1.0f, 0.37f, 0.15f, 0.285f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Oculus_ThermaVision (.ctor: Therma_Variation=0.5, Contrast=3, Burn=0, SceneCut=1)
    {{0.5f, 3.0f, 0.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_NightVision_4 (.ctor: FadeFX=1)
    {{1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_NightVisionFX (.ctor: OnOff=0, Greenness=1, Vignette=1, Vignette_Alpha=1, Distortion=1, Noise=1, Intensity=-1, Line=1, Light=1, Light2=1, Color_R=0, Color_G=0, Color_B=0, _Binocular_Size=0.499, _Binocular_Smooth=0.113, _Binocular_Dist=0.286)
    {{0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, -1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.499f, 0.113f, 0.286f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Alien_Vision (.ctor: Therma_Variation=0.5, Speed=0.5, Burn=0, SceneCut=1)
    {{0.5f, 0.5f, 0.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_TV_50 (.ctor: Fade=1)
    {{1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_TV_Tiles (.ctor: Size=1, Intensity=4, StretchX=0.6, StretchY=0.4, Fade=0.6)
    {{1.0f, 4.0f, 0.6f, 0.4f, 0.6f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_TV_Vcr (.ctor: Distortion=1)
    {{1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_TV_Video3D (.ctor: TimeX=1)
    {{}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_FX_Ascii (.ctor: Value=1, Fade=1)
    {{1.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_FX_DarkMatter (.ctor: Speed=0.8, Intensity=1, PosX=0.5, PosY=0.5, Zoom=0.33, DarkIntensity=2)
    {{0.8f, 1.0f, 0.5f, 0.5f, 0.33f, 2.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_FX_DigitalMatrix (.ctor: Size=1, ColorR=-1, ColorG=1, ColorB=-1, Speed=1)
    {{1.0f, -1.0f, 1.0f, -1.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_FX_DigitalMatrixDistortion (.ctor: Size=1.4, Distortion=2.3, Speed=0.5)
    {{1.4f, 2.3f, 0.5f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_FX_Drunk (.ctor: Value=6, Speed=1, Distortion=0, DistortionWave=0, Wavy=1, Fade=1, ColoredChange=0, ColoredSaturate=1)
    {{6.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_FX_Drunk2 (.ctor: Value=1, Value2=1, Value3=1, Value4=1)
    {{1.0f, 1.0f, 1.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_FX_Hexagon (.ctor: TimeX=1)
    {{}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_FX_Hexagon_Black (.ctor: Value=1)
    {{1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_FX_Hypno (.ctor: Speed=1, Red=0, Green=1, Blue=1)
    {{1.0f, 0.0f, 1.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_FX_InverChromiLum (.ctor: TimeX=1)
    {{}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_FX_Plasma (.ctor: Value=6)
    {{6.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_FX_Screens (.ctor: Tiles=8, Speed=0.25, PosX=0, PosY=0, color=(0,1,1,1))
    //   6.533：`newobj Color @0x13B3B` ⇒ 0x00FFFFFF（原兜底白）
    {{8.0f, 0.25f, 0.0f, 0.0f}, {0xFF00FFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_FX_superDot (.ctor: TimeX=1)
    {{}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_FX_8bits (.ctor: ResolutionX=160, ResolutionY=240, Brightness=0)
    {{160.0f, 240.0f, 0.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Drawing_CellShading (.ctor: EdgeSize=0.1, ColorLevel=4)
    {{0.1f, 4.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Drawing_CellShading2 (.ctor: EdgeSize=0.1, ColorLevel=4, Blur=1)
    {{0.1f, 4.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Drawing_Crosshatch (.ctor: Width=2)
    {{2.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Drawing_Curve (.ctor: Size=1)
    {{1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Drawing_EnhancedComics (.ctor: DotSize=0.15, _ColorR=0.9, _ColorG=0.4, _ColorB=0.4, _Blood=0.5, _SmoothStart=0.02, _SmoothEnd=0.1, ColorRGB=red)
    {{0.15f, 0.9f, 0.4f, 0.4f, 0.5f, 0.02f, 0.1f}, {0xFFFF0000u, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Drawing_Manga (.ctor: DotSize=4.72)
    {{4.72f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Drawing_Manga_Color (.ctor: DotSize=1.6)
    {{1.6f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Drawing_Manga_Flash (.ctor: Size=1, Speed=5, PosX=0.5, PosY=0.5, Intensity=1)
    {{1.0f, 5.0f, 0.5f, 0.5f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Drawing_Manga_Flash_Color (.ctor: Size=1, Speed=5, PosX=0.5, PosY=0.5, Intensity=1,
    //   Color=(0,0.7,1,1))
    //   6.533：`newobj Color @0x10488` ⇒ 0x00B2FFFF（原兜底白）
    {{1.0f, 5.0f, 0.5f, 0.5f, 1.0f}, {0xFF00B2FFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Drawing_Manga_FlashWhite (.ctor: Size=1, Speed=5, PosX=0.5, PosY=0.5, Intensity=1)
    {{1.0f, 5.0f, 0.5f, 0.5f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Drawing_Manga2 (.ctor: DotSize=4.72)
    {{4.72f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Drawing_Manga3 (.ctor: DotSize=4.72)
    {{4.72f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Drawing_Manga4 (.ctor: DotSize=4.72)
    {{4.72f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Drawing_Manga5 (.ctor: DotSize=4.72)
    {{4.72f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Drawing_NewCellShading (.ctor: Threshold=0.2)
    {{0.2f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_AAA_WaterDrop (.ctor: TimeX=1, Distortion=8, SizeX=1, SizeY=0.5, Speed=1)
    {{8.0f, 1.0f, 0.5f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Drawing_BluePrint (.ctor: Pencil_Size=0.0008, Pencil_Correction=0.76, Intensity=1, Speed_Animation=1, Corner_Lose=0.5, Fade_Paper_to_BackColor=0.2, Fade_With_Original=1, Pencil_Color=white, Back_Color=(0.175,0.402,0.687,1))
    {{0.0008f, 0.76f, 1.0f, 1.0f, 0.5f, 0.2f, 1.0f}, {0xFFFFFFFFu, 0xFF2D67AFu}, GenTimeMode::LifeFrom1Wrap100, 1},
    // SRC: CameraFilterPack_Drawing_Paper (.ctor: Pencil_Size=0.0008, Pencil_Correction=0.76, Intensity=1, Speed_Animation=1, Corner_Lose=0.5, Fade_Paper_to_BackColor=0, Fade_With_Original=1, Pencil_Color=(0.156,0.3,0.738,1), Back_Color=white)
    {{0.0008f, 0.76f, 1.0f, 1.0f, 0.5f, 0.0f, 1.0f}, {0xFF284DBCu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 2},
    // SRC: CameraFilterPack_Drawing_Paper2 (.ctor: Pencil_Size=0.0008, Pencil_Correction=0.76, Intensity=1, Speed_Animation=1, Corner_Lose=0.85, Fade_Paper_to_BackColor=0, Fade_With_Original=1, Pencil_Color=(0,0.371,0.78,1), Back_Color=white)
    {{0.0008f, 0.76f, 1.0f, 1.0f, 0.85f, 0.0f, 1.0f}, {0xFF005FC7u, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 3},
    // SRC: CameraFilterPack_Drawing_Paper3 (.ctor: Pencil_Size=0.00125, Pencil_Correction=0.35, Intensity=1, Speed_Animation=1, Corner_Lose=1, Fade_Paper_to_BackColor=0, Fade_With_Original=1, Pencil_Color=(0,0,0,0), Back_Color=white)
    {{0.00125f, 0.35f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0f}, {0x00000000u, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 4},
    // SRC: CameraFilterPack_EyesVision_1 (.ctor: _EyeWave=15, _EyeSpeed=1, _EyeMove=2, _EyeBlink=1)
    {{15.0f, 1.0f, 2.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 5},
    // SRC: CameraFilterPack_EyesVision_2 (.ctor: _EyeWave=15, _EyeSpeed=1, _EyeMove=2, _EyeBlink=1)
    {{15.0f, 1.0f, 2.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 6},
    // SRC: CameraFilterPack_OldFilm_Cutting1 (.ctor: Luminosity=1.5, Vignette=1, Negative=0, Speed=1)
    {{1.5f, 1.0f, 0.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 7},
    // SRC: CameraFilterPack_OldFilm_Cutting2 (.ctor: Luminosity=1, Vignette=1, Negative=0, Speed=5)
    {{1.0f, 1.0f, 0.0f, 5.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 8},
    // SRC: CameraFilterPack_TV_BrokenGlass (.ctor: LightReflect=0.002, Broken_Small=0, Broken_Medium=0, Broken_High=0, Broken_Big=1)
    {{0.002f, 0.0f, 0.0f, 0.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 9},
    // SRC: CameraFilterPack_TV_BrokenGlass2 (.ctor: Bullet_4=1, others=0)
    {{0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 10},
    // SRC: CameraFilterPack_TV_Horror (.ctor: Fade=1, Distortion=1)
    {{1.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 11},
    // 6.531：g8 缺失项 4 支（真值 .ctor 见 impl_spec_twist_flip_water.md §1.4/§2.3/§3.4/§4.4）
    // SRC: CameraFilterPack_Distortion_Twist (.ctor: TimeX=1, CenterX=0.5, CenterY=0.5, Distortion=1, Size=1)
    //   PS 不读 _TimeX ⇒ GenTimeMode::None
    {{1.0f, 0.5f, 0.5f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Distortion_Twist_Square (.ctor: CenterX=0.5, CenterY=0.5, Distortion=0.5, Size=0.25)
    {{0.5f, 0.5f, 0.5f, 0.25f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_FlipScreen (.ctor: FlipX=0, FlipY=0)；UpdateState: flipX||flipY 才 enable
    {{0.0f, 0.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack Light_Water 旧版 (.ctor: TimeX=1, Alpha=0.07, Distance=10, Size=4, Speed=0.4)
    {{0.07f, 10.0f, 4.0f, 0.4f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::ScaledP3Wrap100, 0},
    // SRC: ADOFAI/PolarScreen (globalgamemanagers.assets path_id=8)
    {{}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Color_Adjust_Levels (.ctor: levelMinimum=0, levelMiddle=0.5, levelMaximum=1, minOutput=0, maxOutput=1)
    {{0.0f, 0.5f, 1.0f, 0.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Color_Chromatic_Plus (.ctor: Size=0.55, Smooth=0.26, Offset=0.005)
    {{0.55f, 0.26f, 0.005f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Convert_Normal (.ctor: _Heigh=0.0125, _Intervale=0.0025)
    {{0.0125f, 0.0025f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Distortion_ShockWaveManual (.ctor: PosX=0.5, PosY=0.5, Value=0.5, Size=1)
    {{0.5f, 0.5f, 0.5f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_TV_MovieNoise (.ctor: Fade=0.01, TimeX=1)
    {{0.01f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Broken_Simple (.ctor: _Broke1=1, _Broke2=1, _PosX=0.5, _PosY=0.5)
    {{1.0f, 1.0f, 0.5f, 0.5f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Broken_Spliter (.ctor: _PosX=0.5, _PosY=0.5)
    {{0.5f, 0.5f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_FX_Psycho (.ctor: Distortion=1, TimeX=1)
    {{1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Glitch_Mozaic (.ctor: Intensity=1)
    {{1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Blur_Regular (.ctor: Level=4, Distance=(30,0))
    {{4.0f, 30.0f, 0.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Light_Rainbow (.ctor: Value=1.5, TimeX=1)
    {{1.5f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Light_Rainbow2 (.ctor: Value=1.5, TimeX=1)
    {{1.5f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Pixelisation_Dot (.ctor: Size=0.005, LightBackGround=0.3)
    {{0.005f, 0.3f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_TV_Vintage (.ctor: Distortion=1, TimeX=1)
    {{1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Distortion_Noise (.ctor: Distortion=1)
    {{1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Gradients_Rainbow (.ctor: Switch=1, Fade=1)
    {{1.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_TV_VHS_Rewind (.ctor: Cryptage=1, Parasite=9, Parasite2=12, TimeX=1)
    {{1.0f, 9.0f, 12.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_TV_ARCADE_3 (.ctor: Interferance_Size=1, Interferance_Speed=0.5, Contrast=1, TimeX=1)
    {{1.0f, 0.5f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Vision_Rainbow (.ctor: Speed=1, PosX=0.5, PosY=0.5, Colors=0.5, Vision=0.5, TimeX=1)
    {{1.0f, 0.5f, 0.5f, 0.5f, 0.5f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Vision_Psycho (.ctor: HoleSize=0.6, HoleSmooth=0.3, Color1=0.2, Color2=0.9, TimeX=1)
    {{0.6f, 0.3f, 0.2f, 0.9f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Blur_Bloom (.ctor: Amount=4.5, Glow=0.5)
    {{4.5f, 0.5f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Blur_DitherOffset (.ctor: Level=4, Distance=(30,0), TimeX=1)
    {{4.0f, 30.0f, 0.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Blur_Steam (.ctor: Radius=0.1, Quality=0.75)
    {{0.1f, 0.75f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_TV_ARCADE_2 (.ctor: Interferance_Size=1, Interferance_Speed=0.5, Contrast=1, Fade=1, TimeX=1)
    {{1.0f, 0.5f, 1.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_VHS_Tracking (.ctor: Tracking=1, TimeX=1)
    {{1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Pixelisation_OilPaintHQ (.ctor: Value=2)
    {{2.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_FX_Glitch3 (.ctor: _Glitch=1, _Noise=1, TimeX=1)
    {{1.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_TV_Old_Movie (.ctor: Distortion=1, TimeX=1)
    {{1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Atmosphere_Rain_Pro (.ctor: Fade=1, Intensity=0.5, DirectionX=0.12, Speed=0.275, Size=1.5, Distortion=0.025, StormFlashOnOff=1, DropOnOff=1, TimeX=1)
    {{1.0f, 0.5f, 0.12f, 0.275f, 1.5f, 0.025f, 1.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_TV_ARCADE_Fast (.ctor: Interferance_Size=0.02, Interferance_Speed=0.5, Contrast=1, Fade=1, TimeX=1)
    {{0.02f, 0.5f, 1.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Pixelisation_OilPaint (.ctor: Value=1)
    {{1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Distortion_ShockWave (.ctor: PosX=0.5, PosY=0.5, Speed=1, Size=1, TimeX=1)
    {{0.5f, 0.5f, 1.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Noise_TV (.ctor: Fade=1, Value2=1, Value3=1, Value4=1, TimeX=1)
    {{1.0f, 1.0f, 1.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
};

}  // namespace ho::filters

#pragma once

// 读谱期的小工具：原样搬自 chart.cpp 的匿名 namespace，事件 TU 与 chart.cpp 共用一份。

#include <cctype>

#include <cstdint>

#include <cstdlib>

#include <cstring>

#include <string>

#include <string_view>

#include <unordered_map>

#include <vector>



#include "systems/track/chart.h"

#include "raw_events.h"



namespace ho::parse {



inline uint32_t parse_hex_color(const char* s, size_t len, uint32_t fallback) {
    if (len < 6) return fallback;
    auto hex = [](char c) -> uint32_t {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
        if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
        return 0;
    };
    uint32_t r = (hex(s[0]) << 4) | hex(s[1]);
    uint32_t g = (hex(s[2]) << 4) | hex(s[3]);
    uint32_t b = (hex(s[4]) << 4) | hex(s[5]);
    uint32_t a = 255;
    if (len >= 8) {
        a = (hex(s[6]) << 4) | hex(s[7]);
    }
    return (a << 24) | (b << 16) | (g << 8) | r; // ABGR for D3D11 R8G8B8A8_UNORM
}

struct GenPropSpec {
    FilterType ft;
    uint8_t slot;
    uint8_t kind; // 0=float(/100), 1=raw, 2=color(col[slot]), 3=vec2(p[slot], p[slot+1])
    const char* name;
};

inline constexpr GenPropSpec kGenPropSpecs[] = {
    {FilterType::DistortionAspiration, 0, 0, "filter_Value"},
    {FilterType::DistortionAspiration, 1, 0, "filter_PosX"},
    {FilterType::DistortionAspiration, 2, 0, "filter_PosY"},
    {FilterType::DistortionAspiration, 3, 0, "filter_Value4"},
    {FilterType::DistortionBlackHole, 0, 0, "filter_PositionX"},
    {FilterType::DistortionBlackHole, 1, 0, "filter_PositionY"},
    {FilterType::DistortionBlackHole, 2, 0, "filter_Size"},
    {FilterType::DistortionBlackHole, 3, 0, "filter_Distortion"},
    {FilterType::DistortionWaterDrop, 0, 0, "filter_CenterX"},
    {FilterType::DistortionWaterDrop, 1, 0, "filter_CenterY"},
    {FilterType::DistortionWaterDrop, 2, 0, "filter_WaveIntensity"},
    {FilterType::DistortionWaterDrop, 3, 1, "filter_NumberOfWaves"},
    {FilterType::VisionAura, 0, 0, "filter_Twist"},
    {FilterType::VisionAura, 1, 0, "filter_PosX"},
    {FilterType::VisionAura, 2, 0, "filter_PosY"},
    {FilterType::VisionAura, 3, 0, "filter_Speed"},
    {FilterType::VisionAura, 0, 2, "filter_Color"},
    {FilterType::VisionAuraDistortion, 0, 0, "filter_Twist"},
    {FilterType::VisionAuraDistortion, 1, 0, "filter_PosX"},
    {FilterType::VisionAuraDistortion, 2, 0, "filter_PosY"},
    {FilterType::VisionAuraDistortion, 3, 0, "filter_Speed"},
    {FilterType::VisionAuraDistortion, 0, 2, "filter_Color"},
    {FilterType::VisionCrystal, 0, 0, "filter_Value"},
    {FilterType::VisionCrystal, 1, 0, "filter_X"},
    {FilterType::VisionCrystal, 2, 0, "filter_Y"},
    {FilterType::VisionCrystal, 3, 0, "filter_Value4"},
    {FilterType::VisionDrost, 0, 0, "filter_Intensity"},
    {FilterType::VisionDrost, 1, 0, "filter_Speed"},
    {FilterType::VisionDrost, 2, 0, "filter_Value3"},
    {FilterType::VisionDrost, 3, 0, "filter_Value4"},
    {FilterType::VisionPlasma, 0, 0, "filter_Value"},
    {FilterType::VisionPlasma, 1, 0, "filter_Value2"},
    {FilterType::VisionPlasma, 2, 0, "filter_Intensity"},
    {FilterType::VisionPlasma, 3, 0, "filter_Value4"},
    {FilterType::VisionWarp, 0, 0, "filter_Value"},
    {FilterType::VisionWarp, 1, 0, "filter_Value2"},
    {FilterType::VisionWarp, 2, 0, "filter_Value3"},
    {FilterType::VisionWarp, 3, 0, "filter_Value4"},
    {FilterType::VisionWarp2, 0, 0, "filter_Value"},
    {FilterType::VisionWarp2, 1, 0, "filter_Value2"},
    {FilterType::VisionWarp2, 2, 0, "filter_Intensity"},
    {FilterType::VisionWarp2, 3, 0, "filter_Value4"},
    {FilterType::AAASuperHexagon, 0, 0, "filter_HexaSize"},
    {FilterType::AAASuperHexagon, 1, 0, "filter__BorderSize"},
    {FilterType::AAASuperHexagon, 2, 0, "filter__AlphaHexa"},
    {FilterType::AAASuperHexagon, 3, 0, "filter__SpotSize"},
    {FilterType::AAASuperHexagon, 4, 0, "filter_Radius"},
    {FilterType::AAASuperHexagon, 5, 3, "filter_center"},
    {FilterType::AAASuperHexagon, 0, 2, "filter__BorderColor"},
    {FilterType::AAASuperHexagon, 1, 2, "filter__HexaColor"},
    {FilterType::SpecialBubble, 0, 0, "filter_X"},
    {FilterType::SpecialBubble, 1, 0, "filter_Y"},
    {FilterType::SpecialBubble, 2, 0, "filter_Rate"},
    {FilterType::SpecialBubble, 3, 0, "filter_Value4"},
    {FilterType::RetroLoading, 0, 0, "filter_Speed"},
    {FilterType::AtmosphereSnow8bits, 0, 0, "filter_Threshold"},
    {FilterType::AtmosphereSnow8bits, 1, 0, "filter_Size"},
    {FilterType::AtmosphereSnow8bits, 2, 0, "filter_DirectionX"},
    {FilterType::AtmosphereSnow8bits, 3, 0, "filter_Fade"},
    {FilterType::OculusNightVision1, 0, 0, "filter_Distortion"},
    {FilterType::OculusNightVision1, 1, 0, "filter_Vignette"},
    {FilterType::OculusNightVision1, 2, 0, "filter_Linecount"},
    {FilterType::OculusNightVision2, 0, 0, "filter_FadeFX"},
    {FilterType::OculusNightVision3, 0, 0, "filter_Greenness"},
    {FilterType::OculusNightVision5, 0, 0, "filter_FadeFX"},
    {FilterType::OculusNightVision5, 1, 0, "filter__Size"},
    {FilterType::OculusNightVision5, 2, 0, "filter__Smooth"},
    {FilterType::OculusNightVision5, 3, 0, "filter__Dist"},
    {FilterType::OculusThermaVision, 0, 0, "filter_Therma_Variation"},
    {FilterType::OculusThermaVision, 1, 0, "filter_Contrast"},
    {FilterType::OculusThermaVision, 2, 0, "filter_Burn"},
    {FilterType::OculusThermaVision, 3, 0, "filter_SceneCut"},
    {FilterType::NightVision4, 0, 0, "filter_FadeFX"},
    {FilterType::NightVisionFX, 0, 0, "filter_OnOff"},
    {FilterType::NightVisionFX, 1, 0, "filter_Greenness"},
    {FilterType::NightVisionFX, 2, 0, "filter_Vignette"},
    {FilterType::NightVisionFX, 3, 0, "filter_Vignette_Alpha"},
    {FilterType::NightVisionFX, 4, 0, "filter_Distortion"},
    {FilterType::NightVisionFX, 5, 0, "filter_Noise"},
    {FilterType::NightVisionFX, 6, 0, "filter_Intensity"},
    {FilterType::NightVisionFX, 7, 0, "filter_Line"},
    {FilterType::NightVisionFX, 8, 0, "filter_Light"},
    {FilterType::NightVisionFX, 9, 0, "filter_Light2"},
    {FilterType::NightVisionFX, 10, 0, "filter_Color_R"},
    {FilterType::NightVisionFX, 11, 0, "filter_Color_G"},
    {FilterType::NightVisionFX, 12, 0, "filter_Color_B"},
    {FilterType::NightVisionFX, 13, 0, "filter__Binocular_Size"},
    {FilterType::NightVisionFX, 14, 0, "filter__Binocular_Smooth"},
    {FilterType::NightVisionFX, 15, 0, "filter__Binocular_Dist"},
    {FilterType::AlienVision, 0, 0, "filter_Therma_Variation"},
    {FilterType::AlienVision, 1, 0, "filter_Speed"},
    {FilterType::AlienVision, 2, 0, "filter_Burn"},
    {FilterType::AlienVision, 3, 0, "filter_SceneCut"},
    {FilterType::TV50, 0, 0, "filter_Fade"},
    {FilterType::TVTiles, 0, 0, "filter_Size"},
    {FilterType::TVTiles, 1, 0, "filter_Intensity"},
    {FilterType::TVTiles, 2, 0, "filter_StretchX"},
    {FilterType::TVTiles, 3, 0, "filter_StretchY"},
    {FilterType::TVTiles, 4, 0, "filter_Fade"},
    {FilterType::TVVcr, 0, 0, "filter_Distortion"},
    {FilterType::FXAscii, 0, 0, "filter_Value"},
    {FilterType::FXAscii, 1, 0, "filter_Fade"},
    {FilterType::FXDarkMatter, 0, 0, "filter_Speed"},
    {FilterType::FXDarkMatter, 1, 0, "filter_Intensity"},
    {FilterType::FXDarkMatter, 2, 0, "filter_PosX"},
    {FilterType::FXDarkMatter, 3, 0, "filter_PosY"},
    {FilterType::FXDarkMatter, 4, 0, "filter_Zoom"},
    {FilterType::FXDarkMatter, 5, 0, "filter_DarkIntensity"},
    {FilterType::FXDigitalMatrix, 0, 0, "filter_Size"},
    {FilterType::FXDigitalMatrix, 1, 0, "filter_ColorR"},
    {FilterType::FXDigitalMatrix, 2, 0, "filter_ColorG"},
    {FilterType::FXDigitalMatrix, 3, 0, "filter_ColorB"},
    {FilterType::FXDigitalMatrix, 4, 0, "filter_Speed"},
    {FilterType::FXDigitalMatrixDistortion, 0, 0, "filter_Size"},
    {FilterType::FXDigitalMatrixDistortion, 1, 0, "filter_Distortion"},
    {FilterType::FXDigitalMatrixDistortion, 2, 0, "filter_Speed"},
    {FilterType::FXDrunk, 0, 0, "filter_Value"},
    {FilterType::FXDrunk, 1, 0, "filter_Speed"},
    {FilterType::FXDrunk, 2, 0, "filter_Distortion"},
    {FilterType::FXDrunk, 3, 0, "filter_DistortionWave"},
    {FilterType::FXDrunk, 4, 0, "filter_Wavy"},
    {FilterType::FXDrunk, 5, 0, "filter_Fade"},
    {FilterType::FXDrunk, 6, 0, "filter_ColoredChange"},
    {FilterType::FXDrunk, 7, 0, "filter_ColoredSaturate"},
    {FilterType::FXDrunk2, 0, 0, "filter_Value"},
    {FilterType::FXDrunk2, 1, 0, "filter_Value2"},
    {FilterType::FXDrunk2, 2, 0, "filter_Value3"},
    {FilterType::FXDrunk2, 3, 0, "filter_Value4"},
    {FilterType::FXHexagonBlack, 0, 0, "filter_Value"},
    {FilterType::FXHypno, 0, 0, "filter_Speed"},
    {FilterType::FXHypno, 1, 0, "filter_Red"},
    {FilterType::FXHypno, 2, 0, "filter_Green"},
    {FilterType::FXHypno, 3, 0, "filter_Blue"},
    {FilterType::FXPlasma, 0, 0, "filter_Value"},
    {FilterType::FXScreens, 0, 0, "filter_Tiles"},
    {FilterType::FXScreens, 1, 0, "filter_Speed"},
    {FilterType::FXScreens, 2, 0, "filter_PosX"},
    {FilterType::FXScreens, 3, 0, "filter_PosY"},
    {FilterType::FXScreens, 0, 2, "filter_color"},
    {FilterType::FX8bits, 0, 1, "filter_ResolutionX"},
    {FilterType::FX8bits, 1, 1, "filter_ResolutionY"},
    {FilterType::FX8bits, 2, 0, "filter_Brightness"},
    {FilterType::DrawingCellShading, 0, 0, "filter_EdgeSize"},
    {FilterType::DrawingCellShading, 1, 0, "filter_ColorLevel"},
    {FilterType::DrawingCellShading2, 0, 0, "filter_EdgeSize"},
    {FilterType::DrawingCellShading2, 1, 0, "filter_ColorLevel"},
    {FilterType::DrawingCellShading2, 2, 0, "filter_Blur"},
    {FilterType::DrawingCrosshatch, 0, 0, "filter_Width"},
    {FilterType::DrawingCurve, 0, 0, "filter_Size"},
    {FilterType::DrawingEnhancedComics, 0, 0, "filter_DotSize"},
    {FilterType::DrawingEnhancedComics, 1, 0, "filter__ColorR"},
    {FilterType::DrawingEnhancedComics, 2, 0, "filter__ColorG"},
    {FilterType::DrawingEnhancedComics, 3, 0, "filter__ColorB"},
    {FilterType::DrawingEnhancedComics, 4, 0, "filter__Blood"},
    {FilterType::DrawingEnhancedComics, 5, 0, "filter__SmoothStart"},
    {FilterType::DrawingEnhancedComics, 6, 0, "filter__SmoothEnd"},
    {FilterType::DrawingEnhancedComics, 0, 2, "filter_ColorRGB"},
    {FilterType::DrawingManga, 0, 0, "filter_DotSize"},
    {FilterType::DrawingMangaColor, 0, 0, "filter_DotSize"},
    {FilterType::DrawingMangaFlash, 0, 0, "filter_Size"},
    {FilterType::DrawingMangaFlash, 1, 1, "filter_Speed"},
    {FilterType::DrawingMangaFlash, 2, 0, "filter_PosX"},
    {FilterType::DrawingMangaFlash, 3, 0, "filter_PosY"},
    {FilterType::DrawingMangaFlash, 4, 0, "filter_Intensity"},
    {FilterType::DrawingMangaFlashColor, 0, 0, "filter_Size"},
    {FilterType::DrawingMangaFlashColor, 1, 1, "filter_Speed"},
    {FilterType::DrawingMangaFlashColor, 2, 0, "filter_PosX"},
    {FilterType::DrawingMangaFlashColor, 3, 0, "filter_PosY"},
    {FilterType::DrawingMangaFlashColor, 4, 0, "filter_Intensity"},
    {FilterType::DrawingMangaFlashColor, 0, 2, "filter_Color"},
    {FilterType::DrawingMangaFlashWhite, 0, 0, "filter_Size"},
    {FilterType::DrawingMangaFlashWhite, 1, 1, "filter_Speed"},
    {FilterType::DrawingMangaFlashWhite, 2, 0, "filter_PosX"},
    {FilterType::DrawingMangaFlashWhite, 3, 0, "filter_PosY"},
    {FilterType::DrawingMangaFlashWhite, 4, 0, "filter_Intensity"},
    {FilterType::DrawingManga2, 0, 0, "filter_DotSize"},
    {FilterType::DrawingManga3, 0, 0, "filter_DotSize"},
    {FilterType::DrawingManga4, 0, 0, "filter_DotSize"},
    {FilterType::DrawingManga5, 0, 0, "filter_DotSize"},
    {FilterType::DrawingNewCellShading, 0, 0, "filter_Threshold"},
    {FilterType::AAAWaterDrop, 0, 0, "filter_Distortion"},
    {FilterType::AAAWaterDrop, 1, 0, "filter_SizeX"},
    {FilterType::AAAWaterDrop, 2, 0, "filter_SizeY"},
    {FilterType::AAAWaterDrop, 3, 0, "filter_Speed"},
    {FilterType::DrawingBluePrint, 0, 0, "filter_Pencil_Size"},
    {FilterType::DrawingBluePrint, 1, 0, "filter_Pencil_Correction"},
    {FilterType::DrawingBluePrint, 2, 0, "filter_Intensity"},
    {FilterType::DrawingBluePrint, 3, 0, "filter_Speed_Animation"},
    {FilterType::DrawingBluePrint, 4, 0, "filter_Corner_Lose"},
    {FilterType::DrawingBluePrint, 5, 0, "filter_Fade_Paper_to_BackColor"},
    {FilterType::DrawingBluePrint, 6, 0, "filter_Fade_With_Original"},
    {FilterType::DrawingBluePrint, 0, 2, "filter_Pencil_Color"},
    {FilterType::DrawingBluePrint, 1, 2, "filter_Back_Color"},
    {FilterType::DrawingPaper, 0, 0, "filter_Pencil_Size"},
    {FilterType::DrawingPaper, 1, 0, "filter_Pencil_Correction"},
    {FilterType::DrawingPaper, 2, 0, "filter_Intensity"},
    {FilterType::DrawingPaper, 3, 0, "filter_Speed_Animation"},
    {FilterType::DrawingPaper, 4, 0, "filter_Corner_Lose"},
    {FilterType::DrawingPaper, 5, 0, "filter_Fade_Paper_to_BackColor"},
    {FilterType::DrawingPaper, 6, 0, "filter_Fade_With_Original"},
    {FilterType::DrawingPaper, 0, 2, "filter_Pencil_Color"},
    {FilterType::DrawingPaper, 1, 2, "filter_Back_Color"},
    {FilterType::DrawingPaper2, 0, 0, "filter_Pencil_Size"},
    {FilterType::DrawingPaper2, 1, 0, "filter_Pencil_Correction"},
    {FilterType::DrawingPaper2, 2, 0, "filter_Intensity"},
    {FilterType::DrawingPaper2, 3, 0, "filter_Speed_Animation"},
    {FilterType::DrawingPaper2, 4, 0, "filter_Corner_Lose"},
    {FilterType::DrawingPaper2, 5, 0, "filter_Fade_Paper_to_BackColor"},
    {FilterType::DrawingPaper2, 6, 0, "filter_Fade_With_Original"},
    {FilterType::DrawingPaper2, 0, 2, "filter_Pencil_Color"},
    {FilterType::DrawingPaper2, 1, 2, "filter_Back_Color"},
    {FilterType::DrawingPaper3, 0, 0, "filter_Pencil_Size"},
    {FilterType::DrawingPaper3, 1, 0, "filter_Pencil_Correction"},
    {FilterType::DrawingPaper3, 2, 0, "filter_Intensity"},
    {FilterType::DrawingPaper3, 3, 0, "filter_Speed_Animation"},
    {FilterType::DrawingPaper3, 4, 0, "filter_Corner_Lose"},
    {FilterType::DrawingPaper3, 5, 0, "filter_Fade_Paper_to_BackColor"},
    {FilterType::DrawingPaper3, 6, 0, "filter_Fade_With_Original"},
    {FilterType::DrawingPaper3, 0, 2, "filter_Pencil_Color"},
    {FilterType::DrawingPaper3, 1, 2, "filter_Back_Color"},
    {FilterType::EyesVision1, 0, 0, "filter__EyeWave"},
    {FilterType::EyesVision1, 1, 0, "filter__EyeSpeed"},
    {FilterType::EyesVision1, 2, 0, "filter__EyeMove"},
    {FilterType::EyesVision1, 3, 0, "filter__EyeBlink"},
    {FilterType::EyesVision2, 0, 0, "filter__EyeWave"},
    {FilterType::EyesVision2, 1, 0, "filter__EyeSpeed"},
    {FilterType::EyesVision2, 2, 0, "filter__EyeMove"},
    {FilterType::EyesVision2, 3, 0, "filter__EyeBlink"},
    {FilterType::OldFilmCutting1, 0, 0, "filter_Luminosity"},
    {FilterType::OldFilmCutting1, 1, 0, "filter_Vignette"},
    {FilterType::OldFilmCutting1, 2, 0, "filter_Negative"},
    {FilterType::OldFilmCutting1, 3, 0, "filter_Speed"},
    {FilterType::OldFilmCutting2, 0, 0, "filter_Luminosity"},
    {FilterType::OldFilmCutting2, 1, 0, "filter_Vignette"},
    {FilterType::OldFilmCutting2, 2, 0, "filter_Negative"},
    {FilterType::OldFilmCutting2, 3, 0, "filter_Speed"},
    {FilterType::TVBrokenGlass, 0, 0, "filter_LightReflect"},
    {FilterType::TVBrokenGlass, 1, 0, "filter_Broken_Small"},
    {FilterType::TVBrokenGlass, 2, 0, "filter_Broken_Medium"},
    {FilterType::TVBrokenGlass, 3, 0, "filter_Broken_High"},
    {FilterType::TVBrokenGlass, 4, 0, "filter_Broken_Big"},
    {FilterType::TVBrokenGlass2, 0, 0, "filter_Bullet_1"},
    {FilterType::TVBrokenGlass2, 1, 0, "filter_Bullet_2"},
    {FilterType::TVBrokenGlass2, 2, 0, "filter_Bullet_3"},
    {FilterType::TVBrokenGlass2, 3, 0, "filter_Bullet_4"},
    {FilterType::TVBrokenGlass2, 4, 0, "filter_Bullet_5"},
    {FilterType::TVBrokenGlass2, 5, 0, "filter_Bullet_6"},
    {FilterType::TVBrokenGlass2, 6, 0, "filter_Bullet_7"},
    {FilterType::TVBrokenGlass2, 7, 0, "filter_Bullet_8"},
    {FilterType::TVBrokenGlass2, 8, 0, "filter_Bullet_9"},
    {FilterType::TVBrokenGlass2, 9, 0, "filter_Bullet_10"},
    {FilterType::TVBrokenGlass2, 10, 0, "filter_Bullet_11"},
    {FilterType::TVBrokenGlass2, 11, 0, "filter_Bullet_12"},
    {FilterType::TVHorror, 0, 0, "filter_Fade"},
    {FilterType::TVHorror, 1, 0, "filter_Distortion"},
    // 6.531：g8 缺失项（gen 通道）。槽位=asm 用法反推（真值见 impl_spec_twist_flip_water.md §1.4/§3.4/§4.4）
    //   属性键名沿用原版组件字段名（filter_<字段>），大写/下划线写法待真实谱面核对。
    {FilterType::DistortionTwist, 0, 0, "filter_Distortion"},
    {FilterType::DistortionTwist, 1, 0, "filter_CenterX"},
    {FilterType::DistortionTwist, 2, 0, "filter_CenterY"},
    {FilterType::DistortionTwist, 3, 0, "filter_Size"},
    {FilterType::DistortionTwistSquare, 0, 0, "filter_Distortion"},
    {FilterType::DistortionTwistSquare, 1, 0, "filter_CenterX"},
    {FilterType::DistortionTwistSquare, 2, 0, "filter_CenterY"},
    {FilterType::DistortionTwistSquare, 3, 0, "filter_Size"},
    // 真值（temp\evidence\adofai_src\ffxSetFilterAdvancedPlus.cs:186-194）：原版反射只处理 int/float/Color/Vector2，跳过 bool 字段（flipX/flipY 无法通过 SetFilterAdvanced 写入）
    // {FilterType::FlipScreen, 0, 4, "filter_flipX"},
    // {FilterType::FlipScreen, 1, 4, "filter_flipY"},
    {FilterType::LightWaterOld, 0, 0, "filter_Alpha"},
    {FilterType::LightWaterOld, 1, 0, "filter_Distance"},
    {FilterType::LightWaterOld, 2, 0, "filter_Size"},
    {FilterType::LightWaterOld, 3, 0, "filter_Speed"},
    // 6.613：主程序集单纹理 t0 Batch 1（7 支）
    {FilterType::ColorAdjustLevels, 0, 0, "filter_levelMinimum"},
    {FilterType::ColorAdjustLevels, 1, 0, "filter_levelMiddle"},
    {FilterType::ColorAdjustLevels, 2, 0, "filter_levelMaximum"},
    {FilterType::ColorAdjustLevels, 3, 0, "filter_minOutput"},
    {FilterType::ColorAdjustLevels, 4, 0, "filter_maxOutput"},
    {FilterType::ColorChromaticPlus, 0, 0, "filter_Size"},
    {FilterType::ColorChromaticPlus, 1, 0, "filter_Smooth"},
    {FilterType::ColorChromaticPlus, 2, 0, "filter_Offset"},
    {FilterType::ConvertNormal, 0, 0, "filter__Heigh"},
    {FilterType::ConvertNormal, 1, 0, "filter__Intervale"},
    {FilterType::DistortionShockWaveManual, 0, 0, "filter_PosX"},
    {FilterType::DistortionShockWaveManual, 1, 0, "filter_PosY"},
    {FilterType::DistortionShockWaveManual, 2, 0, "filter_Value"},
    {FilterType::DistortionShockWaveManual, 3, 0, "filter_Size"},
    {FilterType::TVMovieNoise, 0, 0, "filter_Fade"},
    {FilterType::BrokenSimple, 0, 0, "filter__Broke1"},
    {FilterType::BrokenSimple, 1, 0, "filter__Broke2"},
    {FilterType::BrokenSimple, 2, 0, "filter__PosX"},
    {FilterType::BrokenSimple, 3, 0, "filter__PosY"},
    {FilterType::BrokenSpliter, 0, 0, "filter__PosX"},
    {FilterType::BrokenSpliter, 1, 0, "filter__PosY"},
    // 6.614：firstpass 未实现滤镜 Batch 1（8 支）
    {FilterType::FXPsycho, 0, 0, "filter_Distortion"},
    {FilterType::GlitchMozaic, 0, 0, "filter_Intensity"},
    {FilterType::BlurRegular, 0, 1, "filter_Level"},
    {FilterType::BlurRegular, 1, 3, "filter_Distance"},
    {FilterType::LightRainbow, 0, 0, "filter_Value"},
    {FilterType::LightRainbow2, 0, 0, "filter_Value"},
    {FilterType::PixelisationDot, 0, 0, "filter_Size"},
    {FilterType::PixelisationDot, 1, 0, "filter_LightBackGround"},
    {FilterType::TVVintage, 0, 0, "filter_Distortion"},
    {FilterType::DistortionNoise, 0, 0, "filter_Distortion"},
    // 6.615：firstpass 未实现滤镜 Batch 2（5 支）
    {FilterType::GradientsRainbow, 0, 0, "filter_Switch"},
    {FilterType::GradientsRainbow, 1, 0, "filter_Fade"},
    {FilterType::TVVHSRewind, 0, 0, "filter_Cryptage"},
    {FilterType::TVVHSRewind, 1, 0, "filter_Parasite"},
    {FilterType::TVVHSRewind, 2, 0, "filter_Parasite2"},
    {FilterType::TVArcade3, 0, 0, "filter_Interferance_Size"},
    {FilterType::TVArcade3, 1, 0, "filter_Interferance_Speed"},
    {FilterType::TVArcade3, 2, 0, "filter_Contrast"},
    {FilterType::VisionRainbow, 0, 0, "filter_Speed"},
    {FilterType::VisionRainbow, 1, 0, "filter_PosX"},
    {FilterType::VisionRainbow, 2, 0, "filter_PosY"},
    {FilterType::VisionRainbow, 3, 0, "filter_Colors"},
    {FilterType::VisionRainbow, 4, 0, "filter_Vision"},
    {FilterType::VisionPsycho, 0, 0, "filter_HoleSize"},
    {FilterType::VisionPsycho, 1, 0, "filter_HoleSmooth"},
    {FilterType::VisionPsycho, 2, 0, "filter_Color1"},
    {FilterType::VisionPsycho, 3, 0, "filter_Color2"},
    // 6.616：firstpass 未实现滤镜 Batch 3（5 支）
    {FilterType::BlurBloom, 0, 0, "filter_Amount"},
    {FilterType::BlurBloom, 1, 0, "filter_Glow"},
    {FilterType::BlurDitherOffset, 0, 1, "filter_Level"},
    {FilterType::BlurDitherOffset, 1, 3, "filter_Distance"},
    {FilterType::BlurSteam, 0, 0, "filter_Radius"},
    {FilterType::BlurSteam, 1, 0, "filter_Quality"},
    {FilterType::TVArcade2, 0, 0, "filter_Interferance_Size"},
    {FilterType::TVArcade2, 1, 0, "filter_Interferance_Speed"},
    {FilterType::TVArcade2, 2, 0, "filter_Contrast"},
    {FilterType::TVArcade2, 3, 0, "filter_Fade"},
    {FilterType::VHSTracking, 0, 0, "filter_Tracking"},
    // 6.617：firstpass 未实现滤镜 Batch 4（3 支）
    {FilterType::PixelisationOilPaintHQ, 0, 0, "filter_Value"},
    {FilterType::FXGlitch3, 0, 0, "filter__Glitch"},
    {FilterType::FXGlitch3, 1, 0, "filter__Noise"},
    {FilterType::TVOldMovie, 0, 0, "filter_Distortion"},
    // 6.618：firstpass 未实现滤镜 Batch 5（双纹理 2 支）
    {FilterType::AtmosphereRainPro, 0, 0, "filter_Fade"},
    {FilterType::AtmosphereRainPro, 1, 0, "filter_Intensity"},
    {FilterType::AtmosphereRainPro, 2, 0, "filter_DirectionX"},
    {FilterType::AtmosphereRainPro, 3, 0, "filter_Speed"},
    {FilterType::AtmosphereRainPro, 4, 0, "filter_Size"},
    {FilterType::AtmosphereRainPro, 5, 0, "filter_Distortion"},
    {FilterType::AtmosphereRainPro, 6, 0, "filter_StormFlashOnOff"},
    {FilterType::AtmosphereRainPro, 7, 0, "filter_DropOnOff"},
    {FilterType::TVArcadeFast, 0, 0, "filter_Interferance_Size"},
    {FilterType::TVArcadeFast, 1, 0, "filter_Interferance_Speed"},
    {FilterType::TVArcadeFast, 2, 0, "filter_Contrast"},
    {FilterType::TVArcadeFast, 3, 0, "filter_Fade"},
    // 6.758：Batch 1 拆出高级独立滤镜（Pixelisation_OilPaint / Distortion_ShockWave / Noise_TV）
    {FilterType::PixelisationOilPaint, 0, 0, "filter_Value"},
    {FilterType::DistortionShockWave, 0, 0, "filter_PosX"},
    {FilterType::DistortionShockWave, 1, 0, "filter_PosY"},
    {FilterType::DistortionShockWave, 2, 0, "filter_Speed"},
    {FilterType::NoiseTV, 0, 0, "filter_Fade"},
};

inline void parse_gen_filter_props(FilterType ft, std::string_view props, RawFilterEv& rf) {
    if (props.empty()) return;
    auto find_key = [&](const char* name, size_t& val_pos) -> bool {
        const size_t nlen = std::strlen(name);
        size_t q = props.find(name);
        while (q != std::string_view::npos) {
            size_t r = q + nlen;
            if (r >= props.size() || (!std::isdigit(static_cast<unsigned char>(props[r])) && props[r] != '_' && !std::isalpha(static_cast<unsigned char>(props[r])))) {
                while (r < props.size() && (props[r] == ' ' || props[r] == ':' || props[r] == '"')) ++r;
                val_pos = r;
                return true;
            }
            q = props.find(name, q + 1);
        }
        return false;
    };
    for (const auto& sp : kGenPropSpecs) {
        if (sp.ft != ft) continue;
        size_t vp = 0;
        if (!find_key(sp.name, vp) || vp >= props.size()) continue;
        if (sp.kind == 0 || sp.kind == 1) {
            double v = std::atof(props.data() + vp);
            // 6.751：ffxSetFilterAdvancedPlus int 字段向零截断 (int)value，float 字段 /100
            double sv = (sp.kind == 0) ? (v / 100.0) : static_cast<double>(static_cast<int>(v));
            rf.gp[sp.slot] = static_cast<float>(sv);
            rf.gp_mask |= static_cast<uint16_t>(1u << sp.slot);
        } else if (sp.kind == 4) {
            // 6.531：布尔属性（谱面写 "true"/"false"，也可能写 1/0）
            //   atof("true") = 0 ⇒ 必须显式判定字符串
            const bool tv = (props.compare(vp, 4, "true") == 0);
            const double v = tv ? 1.0 : std::atof(props.data() + vp);
            rf.gp[sp.slot] = static_cast<float>(v != 0.0 ? 1.0 : 0.0);
            rf.gp_mask |= static_cast<uint16_t>(1u << sp.slot);
        } else if (sp.kind == 2) {
            size_t end = vp;
            while (end < props.size() && props[end] != '"' && props[end] != ',' && props[end] != ' ' && props[end] != '}') ++end;
            // 6.751：parse_hex_color 返回 0xAABBGGRR，而 gcol/gen_meta/render_pc 约定 0xAARRGGBB，仅此处转换
            {
                uint32_t c_abgr = parse_hex_color(props.data() + vp, end - vp, 0xFFFFFFFFu);
                rf.gcol[sp.slot] = (c_abgr & 0xFF00FF00u) | ((c_abgr & 0x00FF0000u) >> 16) | ((c_abgr & 0x000000FFu) << 16);
            }
            rf.gcol_mask |= static_cast<uint8_t>(1u << sp.slot);
        } else if (sp.kind == 3) {
            if (props[vp] == '[') ++vp;
            while (vp < props.size() && props[vp] == ' ') ++vp;
            double x = std::atof(props.data() + vp);
            size_t comma = props.find(',', vp);
            double y = (comma != std::string_view::npos) ? std::atof(props.data() + comma + 1) : 0.0;
            rf.gp[sp.slot] = static_cast<float>(x);
            rf.gp[sp.slot + 1] = static_cast<float>(y);
            rf.gp_mask |= static_cast<uint16_t>((1u << sp.slot) | (1u << (sp.slot + 1)));
        }
    }
}

inline int32_t intern_image(std::vector<std::string>& names, std::unordered_map<std::string, int32_t>& map, const std::string& fn) {    if (fn.empty()) return -1;
    auto it = map.find(fn);
    if (it != map.end()) return it->second;
    int32_t id = static_cast<int32_t>(names.size());
    names.push_back(fn);
    map.emplace(fn, id);
    return id;
}

// 原版读 eventType 走 `RDUtils.ParseEnum(text, LevelEventType.None)`，而这个函数是
//   `Enum.TryParse<T>(str, ignoreCase: true, out …)`（`RDUtils.cs` ParseEnum / `ADOFAI/LevelEvent.cs:278`）
//   ⇒ **事件名大小写不敏感**：`"playsound"` / `"setHitsound"` / `"SetHoldSound"` 在原版照常生效。
// 我方派发是逐字比较（`chart.cpp` 的 `if (et == "…")` 链），所以读谱时先把拼写归一化成
//   `ADOFAI/LevelEventType.cs` 里的规范名；认不出的原样返回（调用方仍按"未知事件"处理，
//   效果等同原版 ParseEnum 落到 LevelEventType.None）。
inline std::string canon_event_type(const std::string& s) {
    static const std::unordered_map<std::string, std::string> kCanon = [] {
        // 与 ADOFAI\LevelEventType.cs 逐字一致（改那边要同步这里）
        static const char* kNames[] = {
            "None", "SetSpeed", "Twirl", "Checkpoint", "LevelSettings", "SongSettings",
            "TrackSettings", "BackgroundSettings", "CameraSettings", "MiscSettings",
            "EventSettings", "DecorationSettings", "MoveCamera", "CustomBackground",
            "ChangeTrack", "ColorTrack", "AnimateTrack", "RecolorTrack", "MoveTrack",
            "AddDecoration", "AddText", "SetText", "Flash", "SetHitsound", "SetFilter",
            "SetFilterAdvanced", "SetPlanetRotation", "HallOfMirrors", "ShakeScreen",
            "MoveDecorations", "PositionTrack", "RepeatEvents", "Bloom", "Hold",
            "SetHoldSound", "SetConditionalEvents", "ScreenTile", "ScreenScroll",
            "EditorComment", "Bookmark", "CallMethod", "AddComponent", "PlaySound",
            "MultiPlanet", "FreeRoam", "FreeRoamTwirl", "FreeRoamRemove", "FreeRoamWarning",
            "Pause", "AutoPlayTiles", "Hide", "ScaleMargin", "ScaleRadius", "Multitap",
            "TileDimensions", "KillPlayer", "ScalePlanets", "SetFloorIcon", "AddObject",
            "SetObject", "SetDefaultText", "SetFrameRate", "AddParticle", "SetParticle",
            "EmitParticle", "SetInputEvent",
        };
        std::unordered_map<std::string, std::string> m;
        m.reserve(std::size(kNames));
        for (const char* n : kNames) {
            std::string low(n);
            for (char& c : low) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            m.emplace(std::move(low), n);
        }
        return m;
    }();
    std::string low = s;
    for (char& c : low) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    auto it = kCanon.find(low);
    return it == kCanon.end() ? s : it->second;
}

}  // namespace ho::parse

#pragma once
// src\filters\filter_temps.h —— 滤镜求值的接线表（6.559）
//
// 背景：vfx.cpp 的 eval_filters_from_list 原是 2318 行单体函数，里面 79 个滤镜（现 84 个）各占
//   一个 `if (fe.filter_id == FilterType::X) { ... continue; }` 块。6.559 把每个块体整段搬到
//   src\filters\<FilterType>.cpp（块体一字未改），只剩骨架留在 eval.cpp。
//
// 这个头只做一件事：把 eval.cpp 里的「跨事件累积量」和「当前事件上下文」以引用交给滤镜 TU，
//   让搬出去的块体不用改一个字符就能编译（`auto& tar_acc_ns = F.tar_acc_ns;`）。
//   所有权仍全部在 eval.cpp 的 eval_all() 栈上 —— 这里一列引用，没有一份自己的状态。
#include <cstdint>
#include <cstdlib>
#include <vector>

#include "systems/track/chart.h"   // FilterEvent / FilterType
#include "config.h"  // EngineConfig::get().fdbg（块体里的诊断打印）
#include "systems/post/vfx.h"     // VfxState

namespace ho::filters {

struct FilterTemps {
    // —— 当前事件（每次迭代重建） ——
    const FilterEvent& fe;
    float& u;
    VfxState& out;
    const bool& adv_sem;              // advanced 三态语义是否生效（6.535）
    const bool& adv_started_before;   // 这个 (目标, 滤镜) 以前跑过 StartEffect 吗
    const bool& adv_reset_before;     // 被 disableOthers 回滚到 .ctor 过吗

    // —— 跨事件累积（引用 eval.cpp 的局部量） ——
    int64_t& bliz_acc_ns;
    int64_t& bliz_on_t;
    int64_t& bn_acc_ns;
    int64_t& bn_on_t;
    int64_t& comp_acc_ns;
    int64_t& comp_on_t;
    int64_t& ctv_on_t;
    int64_t& dd2_acc_ns;
    int64_t& dd2_on_t;
    int64_t& dd_on_t;
    int64_t& dfg_on_t;
    int64_t& e80_acc_ns;
    int64_t& e80_on_t;
    int64_t& f50_acc_ns;
    int64_t& f50_on_t;
    uint8_t (&filter_from_adv)[static_cast<size_t>(FilterType::Count)];
    int64_t& flush_acc_ns;
    int64_t& flush_on_t;
    int64_t& funk_acc_ns;
    int64_t& funk_on_t;
    int64_t& fxscan_on_t;
    int64_t& gb_on_t;
    int64_t& gl2_on_t;
    int64_t& led_acc_ns;
    int64_t& led_on_t;
    int64_t& rain_acc_ns;
    int64_t& rain_on_t;
    int64_t& tar_acc_ns;
    int64_t& tar_on_t;
    int64_t& tflip_acc_ns;
    int64_t& tflip_on_t;
    bool& tv_seen;
    int64_t& tv_t0_ns;
    int64_t& tvd_on_t;
    int64_t& tvh_acc_ns;
    int64_t& tvh_on_t;
    int64_t& tvo_on_t;
    int64_t& tvq_on_t;
    int64_t& zebra_acc_ns;
    int64_t& zebra_on_t;
    int64_t& arc_acc_ns;   // 6.578：Arcade(TV_ARCADE) 的 _TimeX 区间累加（同口径）
    int64_t& arc_on_t;
    int64_t& glitch_acc_ns;   // 6.749：Legacy FX_Glitch1 的 _TimeX 区间累加（同口径）
    int64_t& glitch_on_t;

    // ffxSetFilterAdvancedPlus 的三态取值：given / 0（首启未给）/ current 或 .ctor。
    //   原样搬自 eval_filters_from_list 里的 [&] lambda（6.535 真值见 eval.cpp 注释）。
    float ap(bool provided, float given, float ctor_def, float current) const {
        if (!adv_sem) return provided ? given : ctor_def;
        if (provided) return given;
        if (!adv_started_before) return 0.0f;
        return adv_reset_before ? ctor_def : current;
    }
};

// 驱动：初始化 → 逐个事件 → 收尾（定义在 eval.cpp）
void eval_all(const std::vector<FilterEvent>& events, int64_t t_ns, int target_plane, VfxState& out,
              bool legacy_tween = false);

// 一个滤镜一个 TU
void apply_OldMovie2(FilterTemps&);
void apply_BlurHole(FilterTemps&);
void apply_RadialBlur(FilterTemps&);
void apply_RadialBlur16(FilterTemps&);
void apply_GradTherma(FilterTemps&);
void apply_GradNeon(FilterTemps&);
void apply_BrightContrastSat(FilterTemps&);
void apply_ColorsBrightness(FilterTemps&);
void apply_BleachBypass(FilterTemps&);
void apply_EdgeBlackLine(FilterTemps&);
void apply_BlurNoise(FilterTemps&);
void apply_FXGlitch2(FilterTemps&);
void apply_TVNoise(FilterTemps&);
void apply_DistortionDream2(FilterTemps&);
void apply_DistortionFlag(FilterTemps&);
void apply_TVVhs(FilterTemps&);
void apply_DistortionDream(FilterTemps&);
void apply_TVDistorted(FilterTemps&);
void apply_TVChromatical(FilterTemps&);
void apply_TVArtefact(FilterTemps&);
void apply_BlurDither2x2(FilterTemps&);
void apply_ColorNoise(FilterTemps&);
void apply_PlanetMars(FilterTemps&);
void apply_Blur(FilterTemps&);
void apply_Arcade(FilterTemps&);
void apply_WideScreenV(FilterTemps&);
void apply_Aberration(FilterTemps&);
void apply_NoiseTV3(FilterTemps&);
void apply_WideScreenH(FilterTemps&);
void apply_WideScreenV_2(FilterTemps&);
void apply_Sharpen(FilterTemps&);
void apply_FlyVision(FilterTemps&);
void apply_FXZebraColor(FilterTemps&);
void apply_WideScreenCircle(FilterTemps&);
void apply_VisionTunnel(FilterTemps&);
void apply_FXDotCircle(FilterTemps&);
void apply_DistortionFlush(FilterTemps&);
void apply_TVVideoflip(FilterTemps&);
void apply_Compression(FilterTemps&);
void apply_Neon(FilterTemps&);
void apply_LED(FilterTemps&);
void apply_Blizzard(FilterTemps&);
void apply_Rain(FilterTemps&);
void apply_Static(FilterTemps&);
void apply_Glitch(FilterTemps&);
void apply_VHS(FilterTemps&);
void apply_TVOld(FilterTemps&);
void apply_TVRgb(FilterTemps&);
void apply_DrawingLaplacian(FilterTemps&);
void apply_DrawingLines(FilterTemps&);
void apply_ColorsNewPosterize(FilterTemps&);
void apply_DistortionHeat(FilterTemps&);
void apply_FilmColorPerfection(FilterTemps&);
void apply_DistortionBigFace(FilterTemps&);
void apply_DistortionLens(FilterTemps&);
void apply_FXSpot(FilterTemps&);
void apply_ColorYUV(FilterTemps&);
void apply_ColorsHSV(FilterTemps&);
void apply_FXMirrorFlag(FilterTemps&);
void apply_ColorsDarkColor(FilterTemps&);
void apply_ColorRGBMul(FilterTemps&);
void apply_ColorsAdjustColorRGB(FilterTemps&);
void apply_ColorsThreshold(FilterTemps&);
void apply_FXScan(FilterTemps&);
void apply_FXGrid(FilterTemps&);
void apply_DrawingComics(FilterTemps&);
void apply_DrawingToon(FilterTemps&);
void apply_FX8bitsGb(FilterTemps&);
void apply_EarthQuake(FilterTemps&);
void apply_SuperComputer(FilterTemps&);
void apply_EdgeEdge(FilterTemps&);
void apply_ColorSwitching(FilterTemps&);
void apply_ColorsRgbClamp(FilterTemps&);
void apply_ExtraRotation(FilterTemps&);
void apply_Dissipation(FilterTemps&);
void apply_FullColors(FilterTemps&);
void apply_ElectricGradient(FilterTemps&);
void apply_Funk(FilterTemps&);
void apply_EightiesTV(FilterTemps&);
void apply_FiftiesTV(FilterTemps&);
void apply_HexagonBlack(FilterTemps&);
void apply_OilPaint(FilterTemps&);
void apply_FXSuperDot(FilterTemps&);   // 6.582：纯空间量化，无累积量、无参数
void apply_FXTVVideo3D(FilterTemps&);  // 6.583：纯静态（asm 无 cb 引用），无累积量、无参数

}  // namespace ho::filters

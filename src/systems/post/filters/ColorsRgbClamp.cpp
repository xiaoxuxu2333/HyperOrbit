// ColorsRgbClamp（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::ColorsRgbClamp))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_ColorsRgbClamp(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto& filter_from_adv = F.filter_from_adv;   // 数组引用

            // 6.378：CameraFilterPack/Colors_RgbClamp。真值 rgbclamp_p1.asm（ps 全式）：
            //   逐通道 max/min 到 [Start, End]（R/G/B 各自），再整体 max 到 RGB_Start、min 到 RGB_End；
            //   alpha 直通。intensity 不进计算（组件无强度字段），全部自由度都在 filterProperties。
            //   .ctor 只赋 4 个 End=1.0（Red/Green/Blue/RGB），Start 是字段默认 0.0 ⇒ 缺省恒等。
            //   谱面值是百分比（0..100），这里统一 /100。
            if (fe.enabled) {
                out.rgbc_on = true;
                out.rgbc_r0 = fe.clamp_r0 * 0.01f;
                out.rgbc_r1 = fe.clamp_r1 * 0.01f;
                out.rgbc_g0 = fe.clamp_g0 * 0.01f;
                out.rgbc_g1 = fe.clamp_g1 * 0.01f;
                out.rgbc_b0 = fe.clamp_b0 * 0.01f;
                out.rgbc_b1 = fe.clamp_b1 * 0.01f;
                out.rgbc_s0 = fe.clamp_s0 * 0.01f;
                out.rgbc_s1 = fe.clamp_s1 * 0.01f;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.rgbc_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            return;
}

}  // namespace ho::filters

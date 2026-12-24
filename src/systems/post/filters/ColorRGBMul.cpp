// ColorRGBMul（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::ColorRGBMul))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_ColorRGBMul(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;

            // 6.433：CameraFilterPack_Color_RGB —— 材质 _ColorRGB 与整帧逐通道相乘
            //   真值（temp\crgb）：props "4080ff" ⇒ 输出 RGB 均值比 = 0.250/0.501/1.000
            if (fe.enabled) {
                uint32_t c = (fe.cp_rgbcol != 0u) ? fe.cp_rgbcol : 0xFFFFFFu;
                out.rgbmul_on = true;
                out.rgbmul_r = static_cast<float>((c >> 16) & 0xFF) / 255.0f;
                out.rgbmul_g = static_cast<float>((c >> 8) & 0xFF) / 255.0f;
                out.rgbmul_b = static_cast<float>(c & 0xFF) / 255.0f;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.rgbmul_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            return;
}

}  // namespace ho::filters

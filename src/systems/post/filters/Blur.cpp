// Blur（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::Blur))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_Blur(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto ap = [&F](bool p, float g, float c, float cur) { return F.ap(p, g, c, cur); };
    auto& u = F.u;

            if (EngineConfig::get().fdbg) {
                std::fprintf(stderr, "[FxBlur] t=%.3f en=%d movie=%d r=%.1f f=%.1f fast=%d u=%.3f\n",
                             static_cast<double>(fe.t_ns) / 1e9, static_cast<int>(fe.enabled),
                             static_cast<int>(fe.cp_movie), static_cast<double>(fe.cp_radius),
                             static_cast<double>(fe.cp_factor), static_cast<int>(fe.cp_fast),
                             static_cast<double>(u));
            }
            if (!fe.cp_movie) {
                out.blur_movie = 0.0f;   // 更近的一条是别的模糊滤镜，回到近似路径
            } else {
                out.blur_movie = 1.0f;
                if (fe.enabled) {
                    float r = (fe.cp_radius >= 0.0f) ? fe.cp_radius / 100.0f : out.blur_radius;
                    float fc = ap(fe.cp_factor >= 0.0f, fe.cp_factor / 100.0f, 200.0f, out.blur_factor);
                    out.blur_radius += (r - out.blur_radius) * u;
                    out.blur_factor += (fc - out.blur_factor) * u;
                    out.blur_fast = static_cast<float>(fe.cp_fast > 0 ? fe.cp_fast : 1);
                }
                // Blur_Movie(adv) 与 legacy Blur_Blurry 复用 FilterType::Blur 槽；
                // filter_val[Blur] 是 Blurry 的强度槽，不能被 Movie 事件写入，否则 shader
                // Blurry 段在 P3 误触发并回采 gScene 覆盖上游灰度/模糊。清零并跳出通用兜底。
                out.filter_val[static_cast<size_t>(FilterType::Blur)] = 0.0f;
                return;
            }
}

}  // namespace ho::filters

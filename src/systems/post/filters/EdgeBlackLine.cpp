// EdgeBlackLine（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   覆盖：EdgeBlackLine / EdgeGolden / EdgeSigmoid / EdgeSobel
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::EdgeBlackLine) || fe.filter_id == static_cast<uint8_t>(FilterType::EdgeGolden) || fe.filter_id == static_cast<uint8_t>(FilterType::EdgeSobel) || fe.filter_id == static_cast<uint8_t>(FilterType::EdgeSigmoid))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_EdgeBlackLine(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto& u = F.u;

            if (fe.enabled) {
                int kind = 1;
                if (fe.filter_id == static_cast<uint8_t>(FilterType::EdgeGolden)) kind = 2;
                else if (fe.filter_id == static_cast<uint8_t>(FilterType::EdgeSobel)) kind = 3;
                else if (fe.filter_id == static_cast<uint8_t>(FilterType::EdgeSigmoid)) kind = 4;
                float tg = (fe.cp_edge_gain > -9000.0f) ? (fe.cp_edge_gain / 100.0f) : 3.0f;
                out.edge_kind = kind;
                if (!out.edge_on) out.edge_gain = tg;
                else out.edge_gain += (tg - out.edge_gain) * u;
                out.edge_fade += (1.0f - out.edge_fade) * u;
                out.edge_on = true;
                if (EngineConfig::get().fdbg) {
                    std::fprintf(stderr, "[Edge] t=%.3f kind=%d gain=%.3f (raw=%.1f)\n",
                                 static_cast<double>(fe.t_ns) / 1e9, kind,
                                 static_cast<double>(tg), static_cast<double>(fe.cp_edge_gain));
                }
            } else {
                // 关掉 = 组件销毁 ⇒ 立即不渲染（无 to-identity 过渡量，用 fade 收尾）
                out.edge_fade += (0.0f - out.edge_fade) * u;
                if (u >= 1.0f) { out.edge_on = false; out.edge_fade = 0.0f; out.edge_kind = 0; out.edge_gain = 3.0f; }
            }
            return;
}

}  // namespace ho::filters

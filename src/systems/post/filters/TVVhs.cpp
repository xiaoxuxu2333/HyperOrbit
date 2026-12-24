// TVVhs（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::TVVhs))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_TVVhs(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto ap = [&F](bool p, float g, float c, float cur) { return F.ap(p, g, c, cur); };
    int64_t& tvh_acc_ns = F.tvh_acc_ns;
    int64_t& tvh_on_t = F.tvh_on_t;
    auto& u = F.u;

            // tvh_01.asm：cb0[2] = (_TimeX, _Value, _Value2, _Value3)，cb0[3].x = _Value4
            if (EngineConfig::get().fdbg)
                std::fprintf(stderr, "[THB] t=%.3f en=%d hf=%d ha=%d hz=%d hs=%d cf=%g ca=%g cz=%g cs=%g\n",
                             static_cast<double>(fe.t_ns) / 1e9, static_cast<int>(fe.enabled),
                             static_cast<int>(fe.has_fade), static_cast<int>(fe.has_aber),
                             static_cast<int>(fe.has_zoomfade), static_cast<int>(fe.has_zoomspeed),
                             static_cast<double>(fe.cp_fade),
                             static_cast<double>(fe.cp_aber), static_cast<double>(fe.cp_zoomfade),
                             static_cast<double>(fe.cp_zoomspeed));
            if (fe.enabled) {
                // 6.533：四处缺省判定统一改读 has_* 掩码（原 < −0.5f 在 clamp 后恒 false ⇒ 缺省永不生效）
                float cr = ap(fe.has_fade, fe.cp_fade / 100.0f, 64.0f, out.tvh_cryp);
                float pa = ap(fe.has_aber, fe.cp_aber / 100.0f, 32.0f, out.tvh_para);
                float ca = ap(fe.has_zoomfade, fe.cp_zoomfade / 100.0f, 0.0f, out.tvh_cali);
                float wh = ap(fe.has_zoomspeed, fe.cp_zoomspeed / 100.0f, 1.0f, out.tvh_white);
                if (!out.tvh_on) { out.tvh_cryp = cr; out.tvh_para = pa; out.tvh_cali = ca; out.tvh_white = wh; }
                else {
                    out.tvh_cryp += (cr - out.tvh_cryp) * u;
                    out.tvh_para += (pa - out.tvh_para) * u;
                    out.tvh_cali += (ca - out.tvh_cali) * u;
                    out.tvh_white += (wh - out.tvh_white) * u;
                }
                out.tvh_on = true;
                if (tvh_on_t < 0) tvh_on_t = fe.t_ns;
            } else {
                // 6.534：同上，TimeX 冻结而不是归 1 重来
                if (tvh_on_t >= 0) {
                    tvh_acc_ns += std::max<int64_t>(0, fe.t_ns - tvh_on_t);
                    tvh_on_t = -1;
                }
                out.tvh_on = false;
            }
            return;
}

}  // namespace ho::filters

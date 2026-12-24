// WideScreenV（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   覆盖：WideScreenH / WideScreenV
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::WideScreenV) || (fe.filter_id == static_cast<uint8_t>(FilterType::WideScreenH) && fe.cp_radius >= 0.0f))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_WideScreenV(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto ap = [&F](bool p, float g, float c, float cur) { return F.ap(p, g, c, cur); };
    auto& u = F.u;

            // TV_WideScreen 的 Size/Smooth：两者都是 SetFilterAdvanced 反射写入的组件公共字段
            // （ffxSetFilterAdvancedPlus.cs:446-451 去掉 filter_ 前缀 → Size / Smooth）。
            // shader 口径见 temp\ws_h.asm：X = 0.5 - 0.1778*(1 - Size/100)、Y = f(Smooth)。
            const bool is_v = (fe.filter_id == static_cast<uint8_t>(FilterType::WideScreenV));
            // 6.155：V 落地（6.83 的"原版左右黑边恒 0"是在 174 s 之类 Size≈80 的点上测的，
            //   Size 大时本来就不该有黑边，见下面的线性拟合，不需要"永不落地"）。
            if (is_v) {
                out.ws_v_on = (fe.enabled != 0);
                float& vs = out.ws_v_size;
                float& vsm = out.ws_v_smooth;
                // 6.535：缺省改由 ap() 决定（advanced 首启未给 ⇒ 0 / 已启动 ⇒ 保持当前；legacy ⇒ ctor 0）
                const float tvs = ap(fe.cp_radius >= 0.0f, fe.cp_radius, 0.0f, vs);
                const float tvsm = ap(fe.cp_smooth >= 0.0f, fe.cp_smooth, 0.0f, vsm);
                if (vs < 0.0f) vs = tvs;
                else vs += (tvs - vs) * u;
                if (vsm < 0.0f) vsm = tvsm;
                else vsm += (tvsm - vsm) * u;
                return;
            }
            // 6.82：只有 duration>0 的 H 事件能解闩（data: 9606 dur0 没点回来 / 10798 dur16 点回来了）
            if (fe.duration_ns > 0 && fe.enabled) out.ws_h_block = false;
            float& s = out.ws_h_size;
            float& sm = out.ws_h_smooth;
            const float ths = ap(fe.cp_radius >= 0.0f, fe.cp_radius, 0.0f, s);
            const float thsm = ap(fe.cp_smooth >= 0.0f, fe.cp_smooth, 0.0f, sm);
            if (s < 0.0f) s = ths;
            else s += (ths - s) * u;
            if (sm < 0.0f) sm = thsm;
            else sm += (thsm - sm) * u;
}

}  // namespace ho::filters

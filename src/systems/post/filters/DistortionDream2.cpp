// DistortionDream2（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::DistortionDream2))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_DistortionDream2(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto ap = [&F](bool p, float g, float c, float cur) { return F.ap(p, g, c, cur); };
    int64_t& dd2_acc_ns = F.dd2_acc_ns;
    int64_t& dd2_on_t = F.dd2_on_t;
    auto& u = F.u;

            // dd2_01.asm：cb0[2] = (_TimeX, _Speed, _Distortion)
            if (EngineConfig::get().fdbg)
                std::fprintf(stderr, "[D2B] t=%.3f en=%d hasf=%d hasz=%d cf=%g cz=%g\n",
                             static_cast<double>(fe.t_ns) / 1e9, static_cast<int>(fe.enabled),
                             static_cast<int>(fe.has_fade), static_cast<int>(fe.has_zoomfade),
                             static_cast<double>(fe.cp_fade), static_cast<double>(fe.cp_zoomfade));
            if (fe.enabled) {
                // 谱面 % 口径：组件 ctor D=6←谱600、Speed=5←谱500，两属性运行时均 /100（IL 直传 shader）。
                // 6.533：缺省判定改读 has_fade / has_zoomfade（原 `cp_zoomfade < −0.5f` 被 clamp 抹平后恒 false）
                float dd = ap(fe.has_fade, fe.cp_fade / 100.0f, 1.0f, out.dd2_dist);
                float sp = ap(fe.has_zoomfade, fe.cp_zoomfade / 100.0f, 5.0f, out.dd2_speed);
                if (!out.dd2_on) { out.dd2_dist = dd; out.dd2_speed = sp; }
                else {
                    out.dd2_dist += (dd - out.dd2_dist) * u;
                    out.dd2_speed += (sp - out.dd2_speed) * u;
                }
                out.dd2_on = true;
                if (dd2_on_t < 0) dd2_on_t = fe.t_ns;
            } else {
                // 6.534：原版 en=false 只是组件不再渲染 ⇒ TimeX 冻结；把本段折进 acc，重新启用时接着走
                if (dd2_on_t >= 0) {
                    dd2_acc_ns += std::max<int64_t>(0, fe.t_ns - dd2_on_t);
                    dd2_on_t = -1;
                }
                out.dd2_on = false;
            }
            return;
}

}  // namespace ho::filters

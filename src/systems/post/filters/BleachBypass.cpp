// BleachBypass（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::BleachBypass))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_BleachBypass(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto& u = F.u;

            if (fe.enabled) {
                // bleach_ps.asm（ps_4_0，单参数）：整个公式在 shader 里，CPU 只负责传 V
                //   c = tex(uv) ; L = dot((0.25,0.65,0.10), c.rgb) ; k = sat((L-0.45)*10)
                //   screen = 1 - 2*(1-L)*(1-c) ; blend = 2cL + k*(screen - 2cL)
                //   V = cb0[2].y ; out.rgb = c*(1-V*c.a) + (c.a*V)*blend ; out.a = c.a
                // IL（il_all.txt:4962）：OnRenderImage 里 SetFloat("_TimeX", TimeX)、SetFloat("_Value", Value)、
                //   SetVector("_ScreenResolution")。shader 只读 cb0[2].y 与 cb0[4]（_MainTex_ST），
                //   ⇒ cb0[2].y = _Value，_TimeX 没有被读（时间项在本滤镜里无效）。
                // .ctor：TimeX = 1、Value = 1 ⇒ 无 props 时是 100% 漂白。
                // 谱面键名是 filter_Value（单下划线，字段名 Value），百分比 /100。
                float tv = (fe.cp_bleach > -9000.0f) ? (fe.cp_bleach / 100.0f) : 1.0f;
                if (!out.cbleach_on) out.cbleach_val = tv;
                else out.cbleach_val += (tv - out.cbleach_val) * u;
                out.cbleach_on = true;
                if (EngineConfig::get().fdbg) {
                    std::fprintf(stderr, "[Cbleach] t=%.3f raw=%.1f V=%.3f\n",
                                 static_cast<double>(fe.t_ns) / 1e9, static_cast<double>(fe.cp_bleach),
                                 static_cast<double>(tv));
                }
            } else {
                // 关掉 = 组件销毁 ⇒ 输出回到恒等（V=0 时 out = c）
                out.cbleach_val += (0.0f - out.cbleach_val) * u;
                if (u >= 1.0f) { out.cbleach_on = false; out.cbleach_val = 1.0f; }
            }
            return;
}

}  // namespace ho::filters

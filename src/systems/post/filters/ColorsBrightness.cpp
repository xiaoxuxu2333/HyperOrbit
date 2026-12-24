// ColorsBrightness（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::ColorsBrightness))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_ColorsBrightness(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto& u = F.u;

            if (fe.enabled) {
                // bright_1.asm（ps_4_0，单参数）：
                //   r0.x = cb0[2].x - 1
                //   r0.yz = v0.xy * cb0[3].xy + cb0[3].zw      (_MainTex_ST，默认 1,1,0,0)
                //   r1 = tex2D(s0, r0.yz)
                //   r0.xyz = (B-1) + r1.xyz ; r1.xyz = r1.xyz * B
                //   o0 = (B < 1) ? r1 : r0
                // ⇒ B<1：src*B（变暗）；B>=1：src+(B-1)（加性提亮）。B = _Val = _Brightness。
                // IL（il_all.txt:5065）：OnRenderImage 里 SetFloat("_Val", _Brightness)，
                //   .ctor 缺省 _Brightness = 1.5 ⇒ 无 props 时是 +0.5，不是恒等。
                // 谱面 filter__Brightness 是百分比（ffxSetFilterAdvancedPlus.cs:195 统一 /100）。
                float tb = (fe.cp_bright > -9000.0f) ? (fe.cp_bright / 100.0f) : 1.5f;
                if (!out.cbright_on) out.cbright_val = tb;
                else out.cbright_val += (tb - out.cbright_val) * u;
                out.cbright_on = true;
                if (EngineConfig::get().fdbg) {
                    std::fprintf(stderr, "[Cbright] t=%.3f raw=%.1f B=%.3f\n",
                                 static_cast<double>(fe.t_ns) / 1e9, static_cast<double>(fe.cp_bright),
                                 static_cast<double>(tb));
                }
            } else {
                // 关掉 = 组件销毁 ⇒ 画面回到恒等（B=1），不是回 .ctor 缺省的 1.5
                out.cbright_val += (1.0f - out.cbright_val) * u;
                if (u >= 1.0f) { out.cbright_on = false; out.cbright_val = 1.5f; }
            }
            return;
}

}  // namespace ho::filters

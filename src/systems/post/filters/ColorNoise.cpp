// ColorNoise（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::ColorNoise))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_ColorNoise(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto& u = F.u;

            // colornoise_01.asm（ps_4_0，单 pass）：
            //   uv2 = v0*ST.xy + ST.zw（ST 缺省 = (1,1,0,0) ⇒ uv2 = uv）
            //   n   = frac(sin(dot(uv2,(12.989800,78.233002)))*43758.546875)
            //   out = lerp(src, n, _Noise)                （四通道，n 为标量 ⇒ 灰度噪点）
            // 组件 IL：每帧 SetFloat("_TimeX", TimeX) / SetFloat("_Noise", Noise) / SetVector("_ScreenResolution");
            //   ps 只读 cb0[2].y（=_Noise）与 cb0[4]（=_MainTex_ST），**不读 _TimeX**
            //   ⇒ 噪点图案与 uv 绑定、不随时间变化。
            // .ctor：TimeX = 1、Noise = 0.235。
            // 谱面键名 filter_Noise（%，可负 —— 负值让 lerp 反向外推）。
            float tv = fe.intensity / 100.0f;
            if (fe.enabled) {
                if (!out.cnoise_on) out.cnoise_val = tv;
                else out.cnoise_val += (tv - out.cnoise_val) * u;
                out.cnoise_on = true;
            } else {
                out.cnoise_val += (0.0f - out.cnoise_val) * u;
                if (u >= 1.0f) { out.cnoise_on = false; out.cnoise_val = 0.0f; }
            }
            return;
}

}  // namespace ho::filters

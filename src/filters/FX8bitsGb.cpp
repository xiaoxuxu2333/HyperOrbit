// FX8bitsGb（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::FX8bitsGb))
#include "filters/filter_temps.h"

namespace ho::filters {

void apply_FX8bitsGb(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    int64_t& gb_on_t = F.gb_on_t;

            // 6.420：CameraFilterPackLegacy_FX_8bits_gb（f8gb_01.asm + temp\il_8bits.txt）
            //   shader 只读 cb0[2].x = _TimeX（抖动哈希种子）、cb0[2].w = _Distortion（= Brightness，
            //   加在采样色上；IL 214D-2160：Brightness==0 → 0.001）、cb0[3] = _MainTex_ST。
            //   IL：GetTemporary(160,144) → Blit(src→tmp) → tmp.filterMode=Point → Blit(tmp→dst)
            if (fe.enabled) {
                out.gb_on = true;
                if (gb_on_t < 0) gb_on_t = fe.t_ns;
                // 6.625: scrCamera prefab in ADOFAI serializes CameraFilterPackLegacy_FX_8bits_gb.Brightness = 0.2f
                //   (verified in level1..level29 & resources.assets); SetFilterAdvanced uses .ctor 0.0f -> 0.001f.
                float bv = (fe.cp_gb_bright > -9000.0f) ? fe.cp_gb_bright : (fe.advanced ? 0.0f : 0.2f);
                if (bv == 0.0f) bv = 0.001f;   // IL：Brightness==0 → 0.001
                out.gb_bright = bv;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.gb_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            return;
}

}  // namespace ho::filters

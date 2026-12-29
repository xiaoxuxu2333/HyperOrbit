// Glitch（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::Glitch))
#include "filters/filter_temps.h"

#include <algorithm>

namespace ho::filters {

void apply_Glitch(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto& filter_from_adv = F.filter_from_adv;   // 数组引用

            // 6.749：Legacy FX_Glitch1（真值 glitch1_p1_d.asm + glitch_il.txt）。
            //   ① cb0[2].x = _TimeX：组件 OnRenderImage 每帧 `TimeX += deltaTime`，>100 归零，
            //      进块种子 round(T*4)*37.5 与逐块哈希 round(h*16*T)/h ⇒ **原版是动态的**；
            //      .ctor=1.0，仅启用期间累加，关闭冻结、重开续涨（与 Arcade/Blizzard 同口径）。
            //   ② cb0[2].y = _Value = 组件 Value（.ctor 6.0），只缩放位移与色差；
            //      ffxSetFilterPlus.cs `case Filter.Glitch: break` 空分支 ⇒ intensity 不参与、恒 6.0。
            //   ③ cb0[4] 是 `_MainTex_ST`（TRANSFORM_TEX，值恒 (1,1,0,0)）不是 `_ScreenResolution`；
            //      块种子里的 `round(uv.y*16)/16` 是 16 条横带（不是逐像素行）。
            //   6.596 把 x/y 语义颠倒（把 Value=6 当时间、把反推的 0.75 当强度）导致图案逐帧静止，已废止。
            if (fe.enabled) {
                if (F.glitch_on_t < 0) F.glitch_on_t = fe.t_ns;
                out.glitch_on = true;
                out.filter_val[fe.filter_id] = 6.0f;
            } else {
                if (F.glitch_on_t >= 0) {
                    F.glitch_acc_ns += std::max<int64_t>(0, fe.t_ns - F.glitch_on_t);
                    F.glitch_on_t = -1;
                }
                out.glitch_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            return;
}

}  // namespace ho::filters

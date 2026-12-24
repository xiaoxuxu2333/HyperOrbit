// EarthQuake（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::EarthQuake))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_EarthQuake(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto& filter_from_adv = F.filter_from_adv;   // 数组引用

            // 6.374：CameraFilterPack/FX_EarthQuake。真值 temp\evidence\shaders\eq_p1.asm（46 行）+ eq_il.txt：
            //   shader 引用的只有 cb0[2]=(_TimeX,_Value=Speed,_Value2=X,_Value3=Y) 与 cb0[4]=_MainTex_ST，
            //   _TimeX 是组件寿命（OnRenderImage 里 += deltaTime，>100 归零），Speed/X/Y 由组件字段给。
            //   intensity 字段根本不进计算。反射层未初始化未传字段置 0（非 ctor Speed=15/X=Y=0.008）。
            if (fe.enabled) {
                out.eq_on = true;
                // 真值口径：shader 只读 cb0[2] = (_TimeX, Speed, X, Y)，intensity 完全不进计算。
                //   反射层未传字段置 0（非 ctor Speed=15/X=Y=0.008）；0 ⇒ s1=0、offset=0 恒等。
                out.eq_speed = fe.eq_speed;
                out.eq_x = fe.eq_x;
                out.eq_y = fe.eq_y;
                out.filter_val[fe.filter_id] = 1.0f;   // 兼作 need_post 的"有滤镜"判据（中性=0）
            } else {
                out.eq_on = false;
                out.eq_speed = out.eq_x = out.eq_y = 0.0f;
                // 6.520：关掉时必须把 filter_val 归 0。否则留着的 1.0 会让顺序链判据
                //   `|val-中性|>1e-6` 恒真 ⇒ 每帧凭空多一趟 EarthQuake
                //   （13.62 s 原版 en=False，我方链里却排着 52(1.000)）。
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            return;
}

}  // namespace ho::filters

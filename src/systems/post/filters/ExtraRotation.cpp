// ExtraRotation（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::ExtraRotation))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_ExtraRotation(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto& filter_from_adv = F.filter_from_adv;   // 数组引用

            // 6.379：CameraFilterPack/EXTRA_Rotation。真值 er1.asm（ps_4_0 10 条指令）+ extrarot_il.txt：
            //   ps 只读 cb0[2].y/z/w = (_Value, _Value2, _Value3) = (-Rotation, PositionX, PositionY)；
            //   Value4 不进 ps（IL 里设了但汇编写死 0.5 加数）。intensity 不进计算（组件无强度字段）。
            //   Pos 是 0..100 百分比 ⇒ /100；Rotation 是角度（度），原样取负。
            if (fe.enabled) {
                out.er_on = true;
                out.er_deg = -fe.er_deg;
                out.er_px = fe.er_px * 0.01f;
                out.er_py = fe.er_py * 0.01f;
                out.er_plane = fe.plane;   // 1=Foreground 整幅 / 0=Background 只背景
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.er_on = false;
                out.er_deg = 0.0f;
                out.er_px = 0.5f;
                out.er_py = 0.5f;
                out.er_plane = 1;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            return;
}

}  // namespace ho::filters

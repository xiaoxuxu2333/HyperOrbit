// FXScan（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::FXScan))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_FXScan(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    int64_t& fxscan_on_t = F.fxscan_on_t;

            // 6.426：CameraFilterPack_FX_Scan（fxs_01.asm）
            //   IL：_Value=Size(.025) / _Value2=Speed(1) / _Value3 / _Value4；shader 读 cb0[2].x/.y/.z
            if (fe.enabled) {
                out.fxscan_on = true;
                if (fxscan_on_t < 0) fxscan_on_t = fe.t_ns;
                out.fxscan_size = (fe.cp_scan_size > -9000.0f) ? fe.cp_scan_size : 0.025f;
                if (out.fxscan_size > 1.5f) out.fxscan_size /= 100.0f;   // 百分比量纲
                out.fxscan_speed = (fe.cp_scan_speed > -9000.0f) ? fe.cp_scan_speed : 1.0f;
                if (out.fxscan_speed > 1.5f) out.fxscan_speed /= 100.0f;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.fxscan_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            return;
}

}  // namespace ho::filters

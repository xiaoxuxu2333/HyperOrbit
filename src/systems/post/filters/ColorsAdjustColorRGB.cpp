// ColorsAdjustColorRGB（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::ColorsAdjustColorRGB))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_ColorsAdjustColorRGB(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;

            // 6.431：CameraFilterPack_Colors_Adjust_ColorRGB
            //   真值（temp\colrgb）：谱 10/-5/20/5 ⇒ 组件字段 0.10/-0.05/0.20/0.05
            //   ⇒ 材质 _Value.._Value4 原样。所以谱值只需 /100 一次（signed）。
            if (fe.enabled) {
                out.cargb_on = true;
                out.cargb_r  = (fe.cp_car_r  > -9000.0f) ? fe.cp_car_r  / 100.0f : 0.0f;
                out.cargb_g  = (fe.cp_car_g  > -9000.0f) ? fe.cp_car_g  / 100.0f : 0.0f;
                out.cargb_b  = (fe.cp_car_b  > -9000.0f) ? fe.cp_car_b  / 100.0f : 0.0f;
                out.cargb_br = (fe.cp_car_br > -9000.0f) ? fe.cp_car_br / 100.0f : 0.0f;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.cargb_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            return;
}

}  // namespace ho::filters

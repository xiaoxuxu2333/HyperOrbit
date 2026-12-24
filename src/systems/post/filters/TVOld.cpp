// TVOld（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::TVOld))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_TVOld(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto& filter_from_adv = F.filter_from_adv;   // 数组引用
    int64_t& tvo_on_t = F.tvo_on_t;

            // 6.416：CameraFilterPack/TV_Old。T = _TimeX = 1 + 自「首次被添加」起的连续时长。
            //   实测（temp\otv_old3 逐 T 扫）：05s 开、08s 关、09s 再开，17.5s 帧最匹配
            //   T=13.5 = 1 + (17.5-5)，即禁用期间照样计时（不是 1+3+8.5=12.5）。
            //   组件默认 Distortion 不进计算，intensity 也不进 ⇒ 只维护开位与时间。
            if (fe.enabled) {
                out.tvold_on = true;
                if (tvo_on_t < 0) tvo_on_t = fe.t_ns;   // 只记首次，禁用不清零
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.tvold_on = false;                   // 视觉关闭，但计时继续
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            return;
}

}  // namespace ho::filters

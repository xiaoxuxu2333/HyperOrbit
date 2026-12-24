// VHS（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::VHS))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_VHS(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto& filter_from_adv = F.filter_from_adv;   // 数组引用

            // 6.372：Real_VHS。原版 intensity=0 仍有效果（live DXBC 的 amt 只乘最后一项叠加），
            //   故单独记 on 位；数值仍走 filter_val = fI（0..1），renderer 侧换算 amt = 0.212·fI。
            if (fe.enabled) {
                out.vhs_on = true;
                out.vhs_vintage = (fe.cp_vintage != 0);   // 6.533：原 cp_zoomfade = −100 哨兵，改读显式标志
                out.filter_val[fe.filter_id] = fe.intensity / 100.0f;
                // 6.533：vintage 支曾因哨兵被 clamp 而恒 false（死支），加一条 env 门控打印便于自检
                if (const char* vd = EngineConfig::get().raw("HYPERORBIT_VHSDBG"))
                    std::fprintf(stderr, "[VHS] dbg=%s on=1 vintage=%d fI=%.3f id=%u advanced=%u\n",
                                 vd, out.vhs_vintage ? 1 : 0,
                                 static_cast<double>(out.filter_val[fe.filter_id]),
                                 static_cast<unsigned>(fe.filter_id), static_cast<unsigned>(fe.advanced));
            } else {
                out.vhs_on = false;
                out.vhs_vintage = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            return;
}

}  // namespace ho::filters

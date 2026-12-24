// SetFilter / SetFilterAdvanced 的一次性 tag 版本（SetConditionalEvents 的 TFX_FILTER）。
//   时间轴版本还在 vfx.cpp 的 eval_filters_for_plane（约 300 行，下一批搬进本 TU）。
//   语义：i[2]=clearOthers（先把其它滤镜归零）、i[0]=滤镜槽、i[1]=enabled、f[0]=强度百分比。
#include "events.h"

#include "ev_common.h"

#include <algorithm>

namespace ho::events {

void os_filter(const VfxState::OneShot& o, float prog, VfxState& out) {
    if (o.i[2]) {
        for (size_t fi = 1; fi < static_cast<size_t>(FilterType::Count); ++fi) {
            if (fi != o.i[0]) out.filter_val[fi] = 0.0f;
        }
    }
    if (o.i[0] > 0 && o.i[0] < static_cast<uint8_t>(FilterType::Count)) {
        float target = o.i[1] ? std::clamp(o.f[0] / 100.0f, 0.0f, 3.0f) : 0.0f;
        out.filter_val[o.i[0]] += (target - out.filter_val[o.i[0]]) * prog;
    }
}

}  // namespace ho::events

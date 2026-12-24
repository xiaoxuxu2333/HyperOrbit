// HallOfMirrors（镜厅）—— SRC: scrController.cs:648 EnableHallOfMirrors()
//
// 6.209 证据：它不是镜面 shader，而是「背景相机不清 Color」——
//   `scrCamera.instance.Bgcamstatic.clearFlags = homEnabled ? Depth : Color;`
// 即背景层逐帧叠上去、永不清屏。这里只翻一个 bool，渲染侧照这个标志决定是否清背景层。
#include "events.h"

#include "ev_common.h"

namespace ho::events {

void ev_hall_of_mirrors(EvCtx& c) {
    const Chart& chart = c.chart;
    VfxState& out = c.out;
    out.hall_of_mirrors = false;
    for (const auto& hm : chart.hall_of_mirrors_events) {
        if (hm.t_ns > c.t_ns) break;
        out.hall_of_mirrors = (hm.enabled != 0);
    }
}

void os_hall_of_mirrors(const VfxState::OneShot& o, float prog, VfxState& out) {
    (void)prog;
    out.hall_of_mirrors = (o.i[0] != 0);
}

}  // namespace ho::events

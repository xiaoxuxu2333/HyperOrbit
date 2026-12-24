// ColorsHSV（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::ColorsHSV))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_ColorsHSV(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;

            // 6.437：CameraFilterPack_Colors_HSV —— **原版恒等，永不生效**
            //   IL：该类的 Start() 只有 `ret`，从不执行 Shader.Find ⇒ SCShader 恒为 null
            //   ⇒ OnRenderImage 走 `Graphics.Blit(src, dest)` 分支，材质一次都不用。
            //   真值：props 写入成功（f: _HueShift=90 _Saturation=1.5 _ValueBrightness=1.2），
            //   但 temp\hsv 帧与 noref 逐像素完全一致（|d| = 0.000）⇒ 确认是原版自身的空实现。
            //   这里保留解析但永不开启（shader 里的 HSV 段因此不会被触发）。
            (void)fe;
            out.hsv_on = false;
            return;
}

}  // namespace ho::filters

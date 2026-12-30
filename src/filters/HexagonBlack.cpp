// HexagonBlack（6.577）：legacy SetFilter "HexagonBlack" → CameraFilterPackLegacy_FX_Hexagon_Black。
//   真值 temp\evidence\il_4set.txt（IL，TYPE .CameraFilterPackLegacy_FX_Hexagon_Black）：
//     · 字段只有 TimeX(.ctor 1.0) 与 Value(.ctor 1.0)；OnRenderImage 每帧 TimeX += deltaTime，
//       >100 归零，然后 SetFloat(_TimeX)/SetFloat(_Value)/SetVector(_ScreenResolution, w, h, 0, 0)。
//     · PS（FX_Hexagon_Black_1.asm）**不读 _TimeX** —— 该 uniform 编译后被优化掉，只有
//       _Value 与 _ScreenResolution 进常量缓冲 ⇒ 画面是静态的，不需要累积时间。
//     · ffxSetFilterPlus.cs:161 —— `Value = Mathf.Max(0.2f, fIntensity)`，fIntensity = intensity/100
//       ⇒ 强度下限 0.2，永远不会退化成"看不出效果"，只能靠 enabled=false 关掉。
#include "filters/filter_temps.h"

namespace ho::filters {

void apply_HexagonBlack(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;

    if (fe.enabled) {
        if (fe.advanced) {
            out.hb_value = F.ap(fe.has_fade != 0, fe.cp_fade / 100.0f, 1.0f, out.hb_value);
        } else {
            // EXACT：Mathf.Max(0.2f, fIntensity)，fIntensity = 谱面 intensity / 100
            out.hb_value = std::max(0.2f, fe.intensity / 100.0f);
        }
        out.hb_on = true;
        out.filter_val[fe.filter_id] = out.hb_value;
    } else {
        out.hb_on = false;
        out.filter_val[fe.filter_id] = 0.0f;
    }
    return;
}

}  // namespace ho::filters

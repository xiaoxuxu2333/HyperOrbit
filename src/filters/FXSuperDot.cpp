// FXSuperDot（6.582）：legacy SetFilter "SuperDot" → CameraFilterPackLegacy_FX_superDot。
//   真值：
//     · 组件 IL temp\evidence\il_3left.txt（TYPE .CameraFilterPackLegacy_FX_superDot）字段只有
//       SCShader / TimeX(.ctor 1.0) / SCMaterial；OnRenderImage 只做两件事——
//       SetFloat("_TimeX") 与 SetVector("_ScreenResolution", src.width, src.height, 0, 0)。
//     · PS temp\evidence\ex_3left\camerafilterpacklegacy_fx_superdot_1.asm（22 条指令）**只读
//       cb0[3].xy = _ScreenResolution.xy**；`_TimeX` 与 `_Distortion`（Properties 默认 0.3）
//       都被编译优化掉 ⇒ 本支是**纯空间量化**，无时间累积、无强度参数。
//     · ffxSetFilterPlus.cs:219 的 `case Filter.SuperDot:` 是空 case（fallthrough 到 break）
//       ⇒ 谱面 intensity 对本支完全无效，只能靠 enabled 开关 —— 与 HexagonBlack 的
//       「Value 恒 ≥0.2」不同，这里是**一点参数都没有**。
//   ⚠ 6.563 的 `temp\evidence\shaders\fx_superdot_*.asm` 不可用：ex_sh2.py 的 tag 去掉了
//     `CameraFilterPackLegacy/` 前缀，与 `CameraFilterPack/FX_superDot` 撞名互相覆盖。
//     本支的 asm 由 temp\evidence\ex_sh_exact.py 按全名重导。
#include "filters/filter_temps.h"

namespace ho::filters {

void apply_FXSuperDot(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;

    if (fe.enabled) {
        out.sdot_on = true;
        out.filter_val[fe.filter_id] = 1.0f;
    } else {
        out.sdot_on = false;
        out.filter_val[fe.filter_id] = 0.0f;
    }
    return;
}

}  // namespace ho::filters

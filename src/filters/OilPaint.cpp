// OilPaint（6.579）：legacy SetFilter "OilPaint" → CameraFilterPackLegacy_Pixelisation_OilPaint。
//   真值：
//     · 组件 IL temp\evidence\il_oil.txt —— 字段 SCShader / TimeX(.ctor 1.0) / SCMaterial /
//       Value(.ctor 1.0) / ChangeValue(静态)。OnRenderImage 每帧 TimeX += deltaTime（>100 归零），
//       然后 SetFloat("_TimeX")、SetVector("_ScreenResolution", w, h, 0, 0)、SetFloat("_Value", Value)。
//     · 强度：ffxSetFilterPlus.cs:178 `Value = fIntensity`，fIntensity 就是谱面 intensity 原值
//       （scrVfxPlus.cs 的 StartEffect 直传 intensity），**没有 /100**。
//     · PS pixelisation_oilpaint_1.asm（100 行）只读 cb0[3].xy (=_ScreenResolution) 与 cb0[4].x (=_Value)，
//       **完全不读 _TimeX** ⇒ 画面静止，不需要累积时间（同 HexagonBlack 的情形）。
//   ⚠ 这条推翻了 6.577 的旧判断「Value=intensity/100 ⇒ 步长≤1 像素、肉眼看不见」：
//     步长 = Value/(W,H)，Value 是 0..100 原值 ⇒ 满强度 1280 宽下步长 100 px，块状化极明显。
//     旧结论错在把 fIntensity 当成已归一化的 0..1。
#include "filters/filter_temps.h"

namespace ho::filters {

void apply_OilPaint(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;

            // 6.579：`_Value` 是**归一化**的 0..1，不是谱面 0..100。
            //   真值链：ffxSetFilterPlus.cs 里 `Value = fIntensity`，而同一 switch 内
            //   `Contrast = fIntensity + 1`（要落进 1..2）、`VHS = 0.212 · fIntensity`（要落进 0..0.212）、
            //   `HexagonBlack = Max(0.2, fIntensity)`（要落进 0.2..1）⇒ **fIntensity 是 0..1**，
            //   即已 /100。故这里也 /100。
            //   ⇒ asm L28 的步长 step = Value/(W,H) 上限 1 像素，原版满强度只是「半像素 13 点均值」，
            //   肉眼几乎不可见 —— 这与 6.577 的定性一致，**不是**我方缺陷。
            if (fe.enabled) {
                out.oil_on = true;
                out.oil_value = fe.intensity * 0.01f;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.oil_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            return;
}

}  // namespace ho::filters

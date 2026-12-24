// Glitch（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::Glitch))
#include "filters/filter_temps.h"

namespace ho::filters {

void apply_Glitch(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto& filter_from_adv = F.filter_from_adv;   // 数组引用

            // 6.373：FX_Glitch1（真值 temp\evidence\shaders\glitch1_p1_d.asm）。
            //   cb0[2].x = _Value 恒 6.000（只进块种子）；cb0[2].y = FI 只缩放位移与色差强度。
            //   原版三段实测块位移幅度 32 px(I=0) / 71,75 px(I=50) / 124 px(I=100)，
            //   I=0 : I=100 = 32 : 124 = 0.258 ⇒ intensity=0 走组件默认强度 0.25（不是关），
            //   50/100 走 0.5/1.0。故单独记 on 位，数值仍落 filter_val。
            if (fe.enabled) {
                out.glitch_on = true;
                // 6.596：强度是**常量 0.75**，谱面 intensity 根本不参与。
                //   证据链：① 原版 ffxSetFilterPlus.cs:211 `case Filter.Glitch: break;` 是空分支
                //   （同组 Invert/EightiesTV/Arcade/Neon/Handheld/NightVision/Funk/Tunnel/Weird3D/
                //   EdgeBlackLine/SuperDot 都在这组），SetFilter 的 switch 里不给这支写任何参数；
                //   ② 组件 IL（temp\evidence\glitch_il.txt：`TYPE .CameraFilterPackLegacy_FX_Glitch1`）只有
                //   TimeX / Value / ChangeValue 三个字段，OnRenderImage 只 SetFloat("_TimeX")、
                //   SetFloat("_Value")、SetVector("_ScreenResolution")，**从没有 _Intensity**；
                //   ③ 于是 shader cb0[2].y 只能是 Properties 默认值 ⇒ 恒定。
                //   数值用真值帧反推：glitch1_p1_d.asm 里位移 = 0.1*shift*cb0[2].y，
                //   真值 f5 的 y=150 块位移 −145 px、shift 上限 1.0 ⇒ 192*FI ≈ 145 ⇒ FI ≈ 0.75。
                //   （旧实现写 intensity/100 ⇒ 1.0，位移上限 192 px，比原版大 33%，块数也多 55%。）
                out.filter_val[fe.filter_id] = 0.75f;
            } else {
                out.glitch_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            return;
}

}  // namespace ho::filters

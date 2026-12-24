// OldMovie2（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::OldMovie2))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_OldMovie2(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto ap = [&F](bool p, float g, float c, float cur) { return F.ap(p, g, c, cur); };
    auto& u = F.u;

            if (fe.enabled) {
                float tfps = ap(fe.cp_radius >= 0.0f, fe.cp_radius / 100.0f, 15.0f, out.om2_fps);
                float tcon = ap(fe.cp_factor >= 0.0f, fe.cp_factor / 100.0f, 1.0f, out.om2_contrast);
                float tbrn = ap(fe.cp_aber >= 0.0f, fe.cp_aber / 100.0f, 0.0f, out.om2_burn);
                float tsc  = ap(fe.cp_zoomfade >= 0.0f, fe.cp_zoomfade / 100.0f, 1.0f, out.om2_scenecut);
                // 2026-12-17：原版无 props 的 OldMovie2 帧与无滤镜基线逐字节相同（mean 111.1）⇒ 缺省 fade = 0
                // 6.534 IL 定案（temp\audit\evidence_6534_blurhole_oldmovie.md §2）：`.ctor` @0x1A30C 确实
                //   `ldc.r4 1.0` 给 `Fade`，但 OnRenderImage 每帧 `SetFloat("_Fade", Fade)`（@0x1A26F/1A275/1A27A）
                //   推的值来自 advanced 装配层：ffxSetFilterAdvancedPlus.StartEffect L205
                //   `num3 = flag ? num2 : 0f` ⇒ **事件没传 Fade 且首挂时写 0**，ctor 的 1.0 到不了材质。
                //   shader 侧 om2_fade=0 时整块跳过 / lerp(col, sep·vig, 0)=col 直通 ⇒ 兜底 0.0 正确，勿改成 1.0。
                float tfd  = ap(fe.cp_fade >= 0.0f, fe.cp_fade / 100.0f, 0.0f, out.om2_fade);
                if (!out.om2_on) {
                    out.om2_fps = tfps; out.om2_contrast = tcon; out.om2_burn = tbrn;
                    out.om2_scenecut = tsc; out.om2_fade = tfd;
                    out.om2_t0_ns = fe.t_ns;
                } else {
                    out.om2_fps += (tfps - out.om2_fps) * u;
                    out.om2_contrast += (tcon - out.om2_contrast) * u;
                    out.om2_burn += (tbrn - out.om2_burn) * u;
                    out.om2_scenecut += (tsc - out.om2_scenecut) * u;
                    out.om2_fade += (tfd - out.om2_fade) * u;
                }
                out.om2_on = true;
            } else {
                out.om2_fade += (0.0f - out.om2_fade) * u;
                if (u >= 1.0f || out.om2_fade < 1e-4f) {
                    out.om2_on = false;
                    out.om2_fade = 0.0f;
                }
            }
            return;
}

}  // namespace ho::filters

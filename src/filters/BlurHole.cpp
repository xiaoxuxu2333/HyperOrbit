// BlurHole（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::BlurHole))
#include "filters/filter_temps.h"

namespace ho::filters {

void apply_BlurHole(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto ap = [&F](bool p, float g, float c, float cur) { return F.ap(p, g, c, cur); };
    auto& u = F.u;

            // 6.535 ⑤ 判据（temp\audit\evidence_6535_bh_center_branch.md §⑤，IL 硬证）：走单趟还是四趟
            //   **只看事件 filter 名解析到哪个组件类**，与属性组合无关：
            //     · `CameraFilterPack_Blur_BlurHole`  → Shader.Find("BlurHole")           = 资产 @2803（单 pass）
            //     · `CameraFilterPack_Blur_Tilt_Shift_Hole` → "BlurTiltShift_Hole" = @2659/@2760（四趟，
            //       且组件内 FastFilter>1 才真跑四趟乒乓；FastFilter<=1 直通单 Blit）
            //   ⇒ chart.cpp 已经把类信息编成 `cp_hole`（filter 名含 Tilt_Shift_Hole 才置 1），
            //     这里显式落成状态：hole 支写 `bh_alpha_in = −1` ⇒ shader `bh_four_pass = (bh_alpha_in < −0.5)`。
            //   两套槽位表（EXACT）写在 src\shaders\post.hlsl 的 BlurHole 段注释里（2803 单趟 / 2659 四趟）。
            if (fe.enabled) {
                float tsz = ap(fe.cp_radius >= 0.0f, fe.cp_radius / 100.0f, 10.0f, out.bh_size);
                float trad = ap(fe.cp_factor >= 0.0f, fe.cp_factor / 100.0f, 0.25f, out.bh_radius);
                float tspot = ap(fe.cp_aber >= 0.0f, fe.cp_aber / 100.0f, 1.0f, out.bh_spot);
                // 6.535：Center 走 ap()（ctor 缺省 0.5；advanced 首启未给 ⇒ 0，已启动 ⇒ 保持当前）
                float tcx = ap(fe.cp_movx >= 0.0f, fe.cp_movx, 0.5f, out.bh_cx);
                float tcy = ap(fe.cp_movy >= 0.0f, fe.cp_movy, 0.5f, out.bh_cy);
                // 2026-12-17：原版无 props 的 BlurHole 帧与无滤镜基线逐字节相同（mean 111.1）⇒ 缺省 alpha = 0
                // 6.534 IL 定案（temp\audit\evidence_6534_blurhole_oldmovie.md §1）：字段 `_AlphaBlur` 的
                //   `.ctor` @0x98B3 是 `ldc.r4 1.0`，但 OnRenderImage 每帧 `SetFloat("_Alpha", _AlphaBlur)`
                //   （@0x97E5/97EB/97F0，**字段名 ≠ uniform 名**）推的是 advanced 装配层算出的值：
                //   ffxSetFilterAdvancedPlus.StartEffect L205 `num3 = flag ? num2 : 0f` ⇒ 事件未传
                //   `_AlphaBlur` 且首挂时写 0，ctor 的 1.0 永远到不了材质。shader `_Alpha=0` 时
                //   `lerp(binner, bacc, 0) = col` 直通 ⇒ 兜底 0.0 正确，勿改成 1.0。
                float tab = ap(fe.cp_fade >= 0.0f, fe.cp_fade / 100.0f, 0.0f, out.bh_alpha);
                // 6.533：hole 支由显式标志判定（原为 cp_zoomfade = −100 哨兵，会被 clamp 抹平）
                float tabi = fe.cp_hole ? -static_cast<float>(fe.cp_hole)
                                        : ap(fe.has_zoomfade && fe.cp_zoomfade >= 0.0f,
                                             fe.cp_zoomfade / 100.0f, 0.0f, out.bh_alpha_in);
                out.bh_fast = (fe.cp_fast > 0) ? fe.cp_fast : 8;
                if (!out.bh_on) {
                    out.bh_size = tsz; out.bh_radius = trad; out.bh_spot = tspot;
                    out.bh_cx = tcx; out.bh_cy = tcy; out.bh_alpha = tab; out.bh_alpha_in = tabi;
                } else {
                    out.bh_size += (tsz - out.bh_size) * u;
                    out.bh_radius += (trad - out.bh_radius) * u;
                    out.bh_spot += (tspot - out.bh_spot) * u;
                    out.bh_cx += (tcx - out.bh_cx) * u;
                    out.bh_cy += (tcy - out.bh_cy) * u;
                    out.bh_alpha += (tab - out.bh_alpha) * u;
                    out.bh_alpha_in += (tabi - out.bh_alpha_in) * u;
                }
                out.bh_on = true;
            } else {
                out.bh_alpha += (0.0f - out.bh_alpha) * u;
                out.bh_alpha_in += (0.0f - out.bh_alpha_in) * u;
                if (u >= 1.0f || (out.bh_alpha < 1e-4f && out.bh_alpha_in < 1e-4f)) {
                    out.bh_on = false;
                    out.bh_alpha = 0.0f;
                    out.bh_alpha_in = 0.0f;
                }
            }
            return;
}

}  // namespace ho::filters

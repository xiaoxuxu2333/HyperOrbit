// AddParticle 的「读谱落库」半：装饰循环里把一条装饰推进入口 out.decorations。
#include "deco_temps.h"
#include <cstdio>

namespace ho::events {

void store_add_particle(DecoTemps& T) {
    auto& out = T.out;
    auto& img_map = T.img_map;
    auto& d = T.d;
    auto& img_fn = T.img_fn;
    auto& sol0 = T.sol0;
    auto& sol1 = T.sol1;
    auto& par_alpha = T.par_alpha;
                        // 粒子发射器：按 rate / burst 确定性发射，randomSeed / lifetime 区间 / shape / 曲线走 d.p_*
                        d.kind = 2;
                        if (d.tag.empty()) d.tag = "NO TAG";   // scrDecoration.cs:729-737
                        d.image_id = intern_image(out.image_names, img_map, img_fn);
                        // sizeOverLifetime 是百分比曲线（ToLinearCurve(0.01f)）：直接乘 startSize
                        d.p_sol0 = static_cast<float>(sol0 / 100.0);
                        d.p_sol1 = static_cast<float>(sol1 / 100.0);
                        if (d.p_sol0 < 0.0f) d.p_sol0 = 0.0f;
                        if (d.p_sol1 < 0.0f) d.p_sol1 = 0.0f;
                        d.p_size = d.p_size * 0.01f;                           // Unity startSize 世界单位直径（不含 sol0，sol 在 vfx 采样时乘）
                        d.p_size_lo = d.p_size_lo * 0.01f;
                        d.p_size_hi = d.p_size_hi * 0.01f;
                        d.p_size_end = d.p_size * d.p_sol1;
                        if (d.p_size_end < 0.001f) d.p_size_end = 0.001f;
                        // color 渐变里的平均 alpha 写进颜色 A 通道（原来默认 255 会让粒子整块纯白）
                        if (par_alpha >= 0.0f) {
                            uint32_t aa = static_cast<uint32_t>(std::min(255.0f, std::max(0.0f, par_alpha * 255.0f)) + 0.5f);
                            d.color = (d.color & 0x00FFFFFFu) | (aa << 24);
                        }
                        out.decorations.push_back(std::move(d));

}

}  // namespace ho::events

// AddDecoration 的「读谱落库」半：装饰循环里把一条装饰推进入口 out.decorations。
#include "deco_temps.h"
#include <cstdio>

namespace ho::events {

void store_add_decoration(DecoTemps& T) {
    auto& out = T.out;
    auto& img_map = T.img_map;
    auto& d = T.d;
    auto& img_fn = T.img_fn;
    auto& is_mask_deco = T.is_mask_deco;
                        (void)is_mask_deco;
                        // SRC: scrDecoration.cs:666/729-737 —— tag 按空格拆 token，空集合归一成 "NO TAG"。
                        //   索引侧（vfx.cpp）同样把空 tag 记为 "NO TAG"，这样空 tag 的 MoveDecorations 能命中。
                        if (d.tag.empty()) d.tag = "NO TAG";
                        // SRC: scrDecoration.cs:613 —— maskingTarget 空串归一成 "NO TAG"。
                        if (d.mask_target_tag.empty() || d.mask_target_tag == "null") d.mask_target_tag = "NO TAG";
                        // SRC: scrDecoration.cs:672 —— parallaxOffset 只在 parallax != zero 时生效，
                        //   否则保持 zero（HELLO MIX 的 Zp_고정장식_n1 就靠这条）。
                        if (d.parallax_x == 0.0f && d.parallax_y == 0.0f) {
                            d.parallax_ox = 0.0f;
                            d.parallax_oy = 0.0f;
                        }
                        // SRC: scrDecoration.cs:924 —— croppedPivotOffset = raw / 100（世界单位，
                        //   标准 PPU=100）；本渲染器 1 世界单位 = 1 砖间距，raw 先原样入库，
                        //   解析完成后由 chart_events.cpp 统一除以 100*tile_size 归一化。
                        d.image_id = intern_image(out.image_names, img_map, img_fn);
                        out.decorations.push_back(std::move(d));

}

}  // namespace ho::events

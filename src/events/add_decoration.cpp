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
                        d.image_id = intern_image(out.image_names, img_map, img_fn);
                        out.decorations.push_back(std::move(d));
                    
}

}  // namespace ho::events

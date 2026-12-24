#pragma once
// 装饰链（decorations）的解析期引用束：与 ParseTemps 是同一个套路，
//   只是装饰循环的局部量不同（Decoration d、贴图名、粒子渐变峰值…）。
#include "parse_temps.h"

namespace ho::events {

struct DecoTemps {
    Chart& out;
    std::unordered_map<std::string, int32_t>& img_map;
    Decoration& d;
    std::string& img_fn;
    bool& is_mask_deco;
    double& sol0;
    double& sol1;
    float& par_alpha;
};

// 每个 Add* 一个 TU
void store_add_decoration(DecoTemps&);
void store_add_text(DecoTemps&);
void store_add_particle(DecoTemps&);
void store_add_object(DecoTemps&);

}  // namespace ho::events


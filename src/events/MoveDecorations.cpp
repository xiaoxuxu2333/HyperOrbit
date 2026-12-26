// MoveDecorations 的「读谱落库」半：键读取在 chart.cpp 的事件属性读取器里，运行侧位置见 docs\原版对齐台账.md 6.557 的地图。
#include "parse_temps.h"

namespace ho::events {

void store_move_decorations(ParseTemps& T) {
    auto& out = T.out;
    auto& img_map = T.img_map;
    auto& raw_move_decos = T.raw_move_decos;
    auto& floor = T.floor;
    auto& dur_val = T.dur_val;
    auto& ao_val = T.ao_val;
    auto& px = T.px;
    auto& py = T.py;
    auto& prot = T.prot;
    auto& popac = T.popac;
    auto& cam_ease = T.cam_ease;
    auto& ev_col = T.ev_col;
    auto& ev_tag = T.ev_tag;
    auto& deco_tag = T.deco_tag;
    auto& deco_img = T.deco_img;
    auto& d_sx = T.d_sx;
    auto& d_sy = T.d_sy;
    auto& d_vis = T.d_vis;
    auto& par_x = T.par_x;
    auto& par_y = T.par_y;
    auto& par_ox = T.par_ox;
    auto& par_oy = T.par_oy;
    auto& d_depth = T.d_depth;
    auto& md_mask = T.md_mask;
    auto& mpiv_x = T.mpiv_x;
    auto& mpiv_y = T.mpiv_y;
    auto& mcrop_x = T.mcrop_x;
    auto& mcrop_y = T.mcrop_y;
    auto& morig_w = T.morig_w;
    auto& morig_h = T.morig_h;
    auto& mrel = T.mrel;
    auto& md_mask_type = T.md_mask_type;
    auto& md_use_mdepth = T.md_use_mdepth;
    auto& md_mfront = T.md_mfront;
    auto& md_mback = T.md_mback;
    auto& md_mask_target = T.md_mask_target;
    auto& md_smoothing = T.md_smoothing;
                        int32_t img_id = intern_image(out.image_names, img_map, deco_img);
                        raw_move_decos.push_back({floor, dur_val, ao_val, deco_tag, ev_tag, img_id, px, py, prot, d_sx, d_sy, popac, par_x, par_y, par_ox, par_oy, ev_col, d_depth, d_vis, cam_ease == EaseType::Unset ? EaseType::Linear : cam_ease, md_mask, mpiv_x, mpiv_y, mcrop_x, mcrop_y, morig_w, morig_h, mrel, md_mask_type, md_use_mdepth, md_mfront, md_mback, md_mask_target, md_smoothing});
                    
}

}  // namespace ho::events

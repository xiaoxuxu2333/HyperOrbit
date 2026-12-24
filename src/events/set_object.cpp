// SetObject 的「读谱落库」半：键读取在 chart.cpp 的事件属性读取器里，运行侧位置见 docs\原版对齐台账.md 6.557 的地图。
#include "parse_temps.h"

namespace ho::events {

void store_set_object(ParseTemps& T) {
    auto& raw_set_objects = T.raw_set_objects;
    auto& floor = T.floor;
    auto& dur_val = T.dur_val;
    auto& ao_val = T.ao_val;
    auto& cam_ease = T.cam_ease;
    auto& deco_tag = T.deco_tag;
    auto& so_pcol = T.so_pcol;
    auto& so_pcol2 = T.so_pcol2;
    auto& so_has_pcol = T.so_has_pcol;
    auto& so_has_pcol2 = T.so_has_pcol2;
    auto& so_angle = T.so_angle;
    auto& so_has_angle = T.so_has_angle;
    auto& so_col = T.so_col;
    auto& so_col2 = T.so_col2;
    auto& so_has_col = T.so_has_col;
    auto& so_has_col2 = T.so_has_col2;
    auto& so_coltype_str = T.so_coltype_str;
    auto& so_style_str = T.so_style_str;
    auto& so_has_coltype_str = T.so_has_coltype_str;
    auto& so_has_style_str = T.so_has_style_str;
    auto& so_anim = T.so_anim;
    auto& so_has_anim = T.so_has_anim;
    auto& so_opac = T.so_opac;
    auto& so_has_opac = T.so_has_opac;
    auto& so_icon = T.so_icon;
    auto& so_has_icon = T.so_has_icon;
    auto& so_icon_angle = T.so_icon_angle;
    auto& so_has_icon_angle = T.so_has_icon_angle;
    auto& so_icon_flip = T.so_icon_flip;
    auto& so_has_icon_flip = T.so_has_icon_flip;
    auto& so_red_swirl = T.so_red_swirl;
    auto& so_has_red_swirl = T.so_has_red_swirl;
    auto& so_gray_ss = T.so_gray_ss;
    auto& so_has_gray_ss = T.so_has_gray_ss;
    auto& so_glow_en = T.so_glow_en;
    auto& so_has_glow_en = T.so_has_glow_en;
    auto& so_glow_col = T.so_glow_col;
    auto& so_has_glow_col = T.so_has_glow_col;
    auto& so_outline = T.so_outline;
    auto& so_has_outline = T.so_has_outline;
    auto& so_sync_depth = T.so_sync_depth;
    auto& so_has_sync_depth = T.so_has_sync_depth;
                        // SRC: ffxSetObjectPlus.cs:238-283 —— Decode 全部字段；时序在收尾换算成 t_ns。
                        SetObjectEv so{};
                        so.ease = (cam_ease == EaseType::Unset) ? EaseType::Linear : cam_ease;
                        so.tag = deco_tag;
                        so.planet_color = so_pcol;         so.has_planet_color = so_has_pcol;
                        so.planet_tail_color = so_pcol2;   so.has_planet_tail_color = so_has_pcol2;
                        so.track_angle = static_cast<float>(so_angle); so.has_track_angle = so_has_angle;
                        // FloorDecorationColorType / TrackStyle：与 AddObject 参数（:3186-3194）同一套编号
                        if (so_has_coltype_str) {
                            so.track_color_type = static_cast<uint8_t>(
                                so_coltype_str == "Single" ? 0 : so_coltype_str == "Glow" ? 1 : so_coltype_str == "Blink" ? 2 :
                                so_coltype_str == "Switch" ? 3 : so_coltype_str == "Rainbow" ? 4 : so_coltype_str == "Volume" ? 5 : 0);
                            so.has_track_color_type = 1;
                        }
                        if (so_has_style_str) {
                            so.track_style = static_cast<uint8_t>(
                                so_style_str == "Standard" ? 0 : so_style_str == "Neon" ? 1 : so_style_str == "NeonLight" ? 2 :
                                so_style_str == "Basic" ? 3 : so_style_str == "Gems" ? 4 : so_style_str == "Minimal" ? 5 : 0);
                            so.has_track_style = 1;
                        }
                        so.track_color = so_col;           so.has_track_color = so_has_col;
                        so.sec_track_color = so_col2;      so.has_sec_track_color = so_has_col2;
                        so.track_color_anim = static_cast<float>(so_anim); so.has_track_color_anim = so_has_anim;
                        so.track_opacity = static_cast<float>(so_opac);    so.has_track_opacity = so_has_opac;
                        so.track_icon = so_icon;           so.has_track_icon = so_has_icon;
                        so.track_icon_angle = static_cast<float>(so_icon_angle); so.has_track_icon_angle = so_has_icon_angle;
                        so.track_icon_flipped = so_icon_flip; so.has_track_icon_flipped = so_has_icon_flip;
                        so.track_red_swirl = so_red_swirl; so.has_track_red_swirl = so_has_red_swirl;
                        so.track_gray_ss = so_gray_ss;     so.has_track_gray_ss = so_has_gray_ss;
                        so.track_glow_enabled = so_glow_en; so.has_track_glow_enabled = so_has_glow_en;
                        so.track_glow_color = so_glow_col; so.has_track_glow_color = so_has_glow_col;
                        so.track_icon_outlines = so_outline; so.has_track_icon_outlines = so_has_outline;
                        so.sync_floor_depth = so_sync_depth; so.has_sync_floor_depth = so_has_sync_depth;
                        raw_set_objects.push_back({floor, ao_val, so, dur_val});
                    
}

}  // namespace ho::events

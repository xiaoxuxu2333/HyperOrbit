// AddObject 的「读谱落库」半：装饰循环里把一条装饰推进入口 out.decorations。
#include "config.h"
#include "deco_temps.h"
#include <cstdio>

namespace ho::events {

void store_add_object(DecoTemps& T) {
    auto& out = T.out;
    auto& d = T.d;
                        // SRC: scrDecoration.cs:619-645 —— Planet / Floor / PlayerBubble 三类对象，
                        // 参数全部落进 d.obj；渲染端按 kind==3 + obj.type 应用（当前先入库，应用逐步接）
                        d.kind = 3;
                        if (d.tag.empty()) d.tag = "NO TAG";   // scrDecoration.cs:729-737
                        d.image_id = -1;
                        // SRC: scrDecoration.cs:681-689 —— DecorationType.Object 的透明度取 `trackOpacity/100`
                        // （不是通用 `opacity` 键）；ApplyColor 再把它落到 floor.opacity（scrObjectDecoration.cs:172-179）
                        d.opacity = d.obj.track_opacity;
                        if (EngineConfig::get().decodbg) {
                            std::fprintf(stderr,
                                "[Obj] floor=%d type=%u planetType=%u planetCol=%08x tail=%08x trackType=%u angle=%.2f col=%08x col2=%08x colType=%u anim=%.2f op=%.1f style=%u glow=%u/%08x icon=%u ia=%.2f flip=%u swirl=%u gray=%u bpm=%.1f outline=%u bub=%d,%d,%d,%d\n",
                                d.floor, d.obj.type, d.obj.planet_color_type, d.obj.planet_color, d.obj.planet_tail_color,
                                d.obj.track_type, d.obj.track_angle, d.obj.track_color, d.obj.track2_color,
                                d.obj.track_color_type, d.obj.track_color_anim, d.obj.track_opacity, d.obj.track_style,
                                d.obj.track_glow_en, d.obj.track_glow_color, d.obj.track_icon, d.obj.track_icon_angle,
                                d.obj.track_icon_flipped, d.obj.track_red_swirl, d.obj.track_gray_set_speed,
                                d.obj.track_ss_bpm, d.obj.track_icon_outline,
                                d.obj.bubble_appear_start, d.obj.bubble_appear_end, d.obj.bubble_disappear, d.obj.bubble_spawn);
                        }
                        out.decorations.push_back(std::move(d));
                        // 注意（6.488）：**不许**把 Floor 对象的 trackColor 直接写进真实砖。
                        // 实测原版 obj_parse 谱（floor 3/6 上挂 Floor 对象、trackColor=ff0000）在同刻帧里
                        // 砖面颜色毫无变化（temp\orb\obj_floor_cmp.png、obj_floor_cmp2.png 左图）；
                        // scrObjectDecoration.cs:11-17 里 Floor 对象是 floorObject/floor 的**独立副本装饰**，
                        // 不是改写 listFloors 里的那块砖。渲染端要按"另画一块砖"实现，不能污染 Tile。

}

}  // namespace ho::events

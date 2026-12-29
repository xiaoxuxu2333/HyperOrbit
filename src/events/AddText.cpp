// AddText 的「读谱落库」半：装饰循环里把一条装饰推进入口 out.decorations。
#include "deco_temps.h"
#include <cstdio>

namespace ho::events {

void store_add_text(DecoTemps& T) {
    auto& out = T.out;
    auto& d = T.d;
                        // 原版 scrTextDecoration：Canvas 文字，位置/旋转/缩放/颜色都走通用装饰字段
                        d.kind = 1;
                        if (d.tag.empty()) d.tag = "NO TAG";   // scrDecoration.cs:729-737
                        d.image_id = -1;
                        // 字号固定走 prefab startingSize(=40)×fontScale，事件里没有字号键（scrTextDecoration.cs:50-56）
                        d.font_size = 40.0f;
                        // 显示文本 = GetStringLocalized("decText")；Unity RichTag（<b>/<i>/<size>/<color>）
                        //   交由 ensure_text_texture 在渲染端解析，读谱侧保留原样。
                        out.decorations.push_back(std::move(d));

}

}  // namespace ho::events

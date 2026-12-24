// Bookmark（6.558）：原版是编辑器的时间轴书签（ADOFAI\LevelEvent\Bookmark.cs）：只在编辑器事件列表里画一条竖线，
//   scrLevelMaker 建谱时不消费，播放端对画面/声音零影响。
//   函数体空着是**事实**（原版没有播放侧动作），不是没写完。
#include "parse_temps.h"

namespace ho::events {

void store_bookmark(ParseTemps& T) {
    (void)T;  // 原版无播放侧效果
}

}  // namespace ho::events

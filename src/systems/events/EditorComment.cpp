// EditorComment（6.558）：原版是编辑器里的注释气泡（ADOFAI\LevelEvent\EditorComment.cs），只有编辑器读它，播放端不消费。
//   函数体空着是**事实**（原版没有播放侧动作），不是没写完。
#include "parse_temps.h"

namespace ho::events {

void store_editor_comment(ParseTemps& T) {
    (void)T;  // 原版无播放侧效果
}

}  // namespace ho::events

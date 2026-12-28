// KillPlayer（6.737）—— SRC: ffxKillPlayer.cs
//
// 这个事件的语义容易被误读，先把反编译结论钉在这里：
//   · ffxKillPlayer.StartEffect（:9-29）第一行就是 `if (RDC.auto || currentState >= Fail || noFail) return;`，
//     随后 `conditionalInfo` 全 false 时**什么也不做**（:15-28 那个 flag 分支）。
//     conditionalInfo 由 scnGame.cs:1776-1784 按"该事件 eventTag 是否等于本砖某个 SetConditionalEvents 判定槽的 tag"
//     逐槽置位 ⇒ **独立摆一条 KillPlayer 在原版不会杀玩家**，必须挂在条件事件的某个判定槽上。
//   · 所以本引擎也不给它"到点必杀"的时间轴通道，只把 floor/eventTag 交给 tagged_actions，
//     由 SetConditionalEvents / SetInputEvent 的 tag 派发来触发（TFX_KILL）。
//   · playAnimation / failMessage 两个键：前者只决定爆炸动画是瞬发还是播放，后者是死亡提示文案；
//     本引擎都没有对应表现，读谱时按 `else skip_value()` 的通用路径吞掉，不落库。
#include "events.h"
#include "parse_temps.h"

namespace ho::events {

void store_kill_player(ParseTemps& T) {
    KillEv k{};
    k.floor = T.floor;
    k.angle_offset = static_cast<float>(T.ao_val);
    k.event_tag = T.ev_tag;
    T.out.kill_events.push_back(std::move(k));
}

}  // namespace ho::events

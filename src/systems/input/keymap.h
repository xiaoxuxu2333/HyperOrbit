// systems/input/keymap.h — 键 → 输入 target / 主键 的唯一映射（真值：RDInputType_Keyboard.cs）
// ---------------------------------------------------------------------------
// 真值：
//   RDInputType_Keyboard.cs:151-158   KeyboardFull 的 mainKeys = KeyCode 0..320 ⇒ **任意键都是主键**
//   RDInputType_Keyboard.cs:189-222   Main(WentDown)：任意键按下都算一次 mainPress，
//                                     减去 CountSpecialInput() 的排除表 + keyLimiter 白名单
//   RDInputType_Keyboard.cs:235-306   CountSpecialInput：Escape / Print / SysReq / Alt / Win / Meta /
//                                     Tab / End / F1-F12 恒排除；pausedKeys（Q + 四个方向键）在
//                                     `!isPlaying`（= controller.paused）时排除；方向键在
//                                     `state ∉ {PlayerControl, Fail2}` 时排除（难度选择 UI）
//   RDInputType_Keyboard.cs:91-134    LeftKeys → Action1、RightKeys → Action2、
//                                     ConfirmKeys = {Space, Return, KeypadEnter} → Confirm
//   RDInputType_Keyboard.cs:336-354    方向键 → Left/Right/Up/Down
//   scrPlayer.cs:647-675             HitInputEvent 的 Handle 顺序：Any → Action1 → Action2 → Confirm
//                                     → Up → Down → Left → Right（target 枚举顺序即此）
//   RDInput.cs:181-191               useKeyLimiter = gameworld && 暂停菜单未开
//
// 注意：Space 只属于 Confirm，**不属于** Action1（6.661 前当成 Action1 是错的）。
#pragma once

#include <cstdint>

namespace ho::input {

// InputEventTarget 的顺序（scrPlayer.cs:647-675 的 Handle 调用序）
enum Target : int {
    kAny = 0,
    kAction1,
    kAction2,
    kConfirm,
    kUp,
    kDown,
    kLeft,
    kRight,
    kTargetCount,
};

inline constexpr std::uint8_t bit(int target) {
    return static_cast<std::uint8_t>(1u << target);
}
inline constexpr std::uint8_t kAllTargets = 0xFF;

// 该键命中的 target 位（不含 kAny：Any 由每次 Hit 无条件触发）
std::uint8_t targets_of(int vk);

// 该键是否算「主键」（任意键表 − 排除表）；paused = controller.paused
bool is_main_key(int vk, bool paused);

const char* target_name(int target);

}   // namespace ho::input

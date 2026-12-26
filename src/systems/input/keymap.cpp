// systems/input/keymap.cpp — 键表与排除表（逐条对应 RDInputType_Keyboard.cs 的数组）
#include "systems/input/keymap.h"

#include <cstddef>

namespace ho::input {

namespace {

// ---- Win32 虚拟键码（与 Unity KeyCode 的对应关系见文件头）----
enum : int {
    kVkEscape = 0x1B,
    kVkTab = 0x09,
    kVkReturn = 0x0D,
    kVkSpace = 0x20,
    kVkEnd = 0x23,
    kVkLeft = 0x25,
    kVkUp = 0x26,
    kVkRight = 0x27,
    kVkDown = 0x28,
    kVkSnapshot = 0x2C,   // Print / SysReq（Windows 上同一个键）
    kVkMenu = 0x12,       // Alt（L/R 共用）；带扩展位时另有 0xA4/0xA5
    kVkLMenu = 0xA4,
    kVkRMenu = 0xA5,
    kVkLWin = 0x5B,
    kVkRWin = 0x5C,
    kVkCaps = 0x14,
    kVkLShift = 0xA0,
    kVkRShift = 0xA1,
    kVkSemicolon = 0xBA,
    kVkPlus = 0xBB,
    kVkComma = 0xBC,
    kVkMinus = 0xBD,
    kVkPeriod = 0xBE,
    kVkSlash = 0xBF,
    kVkBackquote = 0xC0,
    kVkLBracket = 0xDB,
    kVkBackslash = 0xDC,
    kVkRBracket = 0xDD,
    kVkQuote = 0xDE,
};

// RDInputType_Keyboard.cs:91-110（KeyboardLeft 的 17 键）
constexpr int kLeftKeys[] = {
    'Q', 'W', 'E', 'R', 'T', kVkCaps, 'A', 'S', 'D', 'F', 'G',
    kVkLShift, 'Z', 'X', 'C', 'V', 'B',
};

// RDInputType_Keyboard.cs:112-134（KeyboardRight 的 20 键）
constexpr int kRightKeys[] = {
    'Y', 'U', 'I', 'O', 'P', kVkLBracket, kVkRBracket, 'H', 'J', 'K', 'L',
    kVkSemicolon, kVkQuote, 'N', 'M', kVkComma, kVkPeriod, kVkSlash, kVkRShift, kVkReturn,
};

// RDInputType_Keyboard.cs:136-141（ConfirmKeys）
constexpr int kConfirmKeys[] = {kVkSpace, kVkReturn};

// RDInputType_Keyboard.cs:17-41（SpecialKeys，恒排除）
constexpr int kSpecialKeys[] = {
    kVkSnapshot, kVkSnapshot, kVkLMenu, kVkRMenu, kVkLWin, kVkRWin, kVkLWin, kVkRWin,
    kVkTab, kVkEnd,
    0x70, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x7B,   // F1..F12
};

// RDInputType_Keyboard.cs:8-15（pausedKeys：Q + 四个方向键）
constexpr int kPausedKeys[] = {'Q', kVkLeft, kVkRight, kVkUp, kVkDown};

template <std::size_t N>
bool in_list(const int (&list)[N], int vk) {
    for (int k : list) {
        if (k == vk) return true;
    }
    return false;
}

}   // namespace

std::uint8_t targets_of(int vk) {
    std::uint8_t m = 0;
    if (in_list(kLeftKeys, vk)) m |= bit(kAction1);
    if (in_list(kRightKeys, vk)) m |= bit(kAction2);   // Return 同属 Confirm + Action2（真值如此）
    if (in_list(kConfirmKeys, vk)) m |= bit(kConfirm);
    switch (vk) {
    case kVkUp: m |= bit(kUp); break;
    case kVkDown: m |= bit(kDown); break;
    case kVkLeft: m |= bit(kLeft); break;
    case kVkRight: m |= bit(kRight); break;
    default: break;
    }
    return m;
}

bool is_main_key(int vk, bool paused) {
    if (vk == kVkEscape) return false;                 // Cancel
    if (in_list(kSpecialKeys, vk)) return false;
    if (paused && in_list(kPausedKeys, vk)) return false;
    return true;
}

const char* target_name(int target) {
    switch (target) {
    case kAny: return "Any";
    case kAction1: return "Action1";
    case kAction2: return "Action2";
    case kConfirm: return "Confirm";
    case kUp: return "Up";
    case kDown: return "Down";
    case kLeft: return "Left";
    case kRight: return "Right";
    default: return "?";
    }
}

}   // namespace ho::input

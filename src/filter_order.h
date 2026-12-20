#pragma once
// ============================================================================
// filter_order.h —— 合成滤镜绘制顺序唯一真值表 + 链管理器
//
// 原版滤镜不是按谱面事件顺序上屏，也不是按滤镜编号排，而是**相机 GameObject 上
// 组件的物理顺序**：Unity 对 OnRenderImage 按组件顺序串行调用，每支只吃上游 RT。
// 所以"合成滤镜的绘制顺序"= 组件链序，分两段：
//
//   [固定段] 预制体自带，顺序写死（VideoBloom / ScreenTile / ScreenScroll 就嵌在中间）
//   [动态段] ffxSetFilterAdvancedPlus.Decode → Setup() 在**谱面加载时** AddComponent，
//            Unity 追加到组件表末尾 ⇒ 顺序 = 谱面 actions 的文件顺序（同类只加一次）
//
// 真值来源（反编译源码，temp\evidence\adofai_src）：
//   ffxSetFilterAdvancedPlus.cs:455  Setup() 在 Decode 里跑，TryGetComponent 命中就复用
//   ffxSetFilterPlus.cs              legacy 只改属性，从不 AddComponent ⇒ 顺序=预制体顺序
//   ffxPlusBase.cs:116-121           startTime = entryTime + angleOffset/180 × 砖时长
//   ffxBloomPlus.cs:31/40            Bloom 写的就是链上第 32 位的 VideoBloom.enabled
//   ffxScreenTilePlus.cs:59          ScreenTile.enabled = (tileX!=1 || tileY!=1)
//
// 实测（OrbitProbe *_filters.txt 的 ## cameraComponents，逐条对过）：
//   grayscale 谱（无任何高级事件）→ Camera 只有 51 个组件 ⇒ 动态段确实是加载期追加
//   smx_combo  → 追加序 52 WSH / 53 Chromatical2 / 54 Blur_Movie / 55 Dream2
//   SUPERMIX   → 追加序 52 Chromatical2 / 53 Blur_Movie / 54 Dream2，BG 13 EXTRA_Rotation
//
// 用法（渲染侧）：
//   filter_order::needs_split({{"CameraFilterPack_TV_Chromatical2", vfx_.chroma_on}, ...})
//   —— 该不该切第二段 pass，由本表说了算，不再在 render.inl 里手写滤镜名单。
// 用法（工具侧）：
//   tools\filter_order.py 直接解析本文件的 kFg / kBg 表，不另存一份顺序。
// ============================================================================

#include <cstddef>
#include <cstring>
#include <initializer_list>
#include <utility>
#include <vector>

namespace filter_order {

enum Flags : unsigned {
    kNonPost = 1u << 0,  // 占组件位但不跑 OnRenderImage（如 FallingPetals 粒子）
    kSplit   = 1u << 1,  // 回采型（B 段）：必须独立成 pass 才能读到上游链结果
    kLegacy  = 1u << 2,  // legacy SetFilter 的目标组件
};

struct Entry {
    const char* cls;   // 组件类名
    int slot;          // GetComponents<Component>() 的 1-based 序号
    unsigned flags;
};

// ---- Foreground：主相机 `Camera` 预制体顺序（Transform/Camera/scrCamera = 1..3）----
inline constexpr Entry kFg[] = {
    {"Blur", 4, 0},
    {"SunShafts", 5, 0},
    {"Grayscale", 6, 0},                                   // UnityStandardAssets，谱面不碰
    {"CameraFilterPackLegacy_Real_VHS", 7, kLegacy},
    {"CameraFilterPackLegacy_FX_Funk", 8, kLegacy},
    {"CameraFilterPackLegacy_TV_LED", 9, kLegacy},
    {"CameraFilterPackLegacy_Noise_TV", 10, kLegacy},
    {"CameraFilterPackLegacy_Distortion_FishEye", 11, kLegacy},
    {"CameraFilterPackLegacy_TV_50", 12, kLegacy},
    {"CameraFilterPackLegacy_TV_80", 13, kLegacy},
    {"CameraFilterPackLegacy_Drawing_Paper", 14, kLegacy},
    {"CameraFilterPackLegacy_TV_ARCADE", 15, kLegacy},
    {"CameraFilterPackLegacy_TV_CompressionFX", 16, kLegacy},
    {"CameraFilterPackLegacy_FX_Glitch1", 17, kLegacy},
    {"CameraFilterPackLegacy_Distortion_Wave_Horizontal", 18, kLegacy},
    {"CameraFilterPackLegacy_Oculus_NightVision1", 19, kLegacy},
    {"CameraFilterPackLegacy_Pixel_Pixelisation", 20, kLegacy},
    {"CameraFilterPackLegacy_Color_Sepia", 21, kLegacy},
    {"CameraFilterPackLegacy_Color_GrayScale", 22, kLegacy},
    {"CameraFilterPackLegacy_Atmosphere_Rain", 23, kLegacy},
    {"CameraFilterPackLegacy_Color_Invert", 24, kLegacy},
    {"CameraFilterPackLegacy_TV_Video3D", 25, kLegacy},
    {"CameraFilterPackLegacy_Blizzard", 26, kLegacy},
    {"CameraFilterPackLegacy_Edge_Neon", 27, kLegacy},
    {"CameraFilterPackLegacy_FX_8bits_gb", 28, kLegacy},
    {"CameraFilterPackLegacy_Atmosphere_Snow_8bits", 29, kLegacy},
    {"CameraMotionBlur", 30, kLegacy},
    {"CameraFilterPackLegacy_Film_Grain", 31, kLegacy},
    {"VideoBloom", 32, 0},                                 // Bloom 事件写它（中间位，不是末段）
    {"CameraFilterPackLegacy_Color_Chromatic_Aberration", 33, kLegacy},
    {"ScreenTile", 34, 0},
    {"ScreenScroll", 35, 0},
    {"PolarScreen", 36, kLegacy},                          // Filter.Tunnel
    {"CameraFilterPack_Antialiasing_FXAA", 37, 0},         // 黑名单，永不启用，但占位
    {"CameraFilterPackLegacy_FX_Hexagon_Black", 38, kLegacy},
    {"CameraFilterPackLegacy_TV_Posterize", 39, kLegacy},
    {"CameraFilterPackLegacy_Blur_Blurry", 40, kLegacy},
    {"CameraFilterPackLegacy_Blur_Focus", 41, kLegacy},
    {"CameraFilterPackLegacy_Sharpen_Sharpen", 42, kLegacy},
    {"CameraFilterPackLegacy_Color_Contrast", 43, kLegacy},
    {"CameraFilterPack_Edge_Sigmoid", 44, 0},
    {"CameraFilterPackLegacy_Edge_BlackLine", 45, kLegacy},
    {"CameraFilterPackLegacy_Pixelisation_OilPaint", 46, kLegacy},
    {"CameraFilterPackLegacy_AAA_WaterDrop", 47, kLegacy},
    {"CameraFilterPackLegacy_Light_Water2", 48, kLegacy},
    {"CameraFilterPackLegacy_FX_superDot", 49, kLegacy},
    {"CameraFilterPackLegacy_Blur_GaussianBlur", 50, kLegacy},
    {"FallingPetals", 51, kLegacy | kNonPost},
};

// ---- Background：`BGMovingCam` 预制体顺序（1..3 同上是基础组件）----
inline constexpr Entry kBg[] = {
    {"Blur", 4, 0},
    {"BloomAndFlares", 5, 0},
    {"SunShafts", 6, 0},
    {"CameraMotionBlur", 7, 0},
    {"scrMatchCameraSize", 8, kNonPost},
    {"Grayscale", 9, 0},
    {"Blur", 10, 0},
    {"Fisheye", 11, 0},
    {"ScreenOverlay", 12, kNonPost},
};

// legacy 滤镜名（谱面 SetFilter 的 filter 值）→ 组件类名。表本身按 Filter enum 顺序，
// 但顺序无意义，查的是映射。
struct LegacyEntry { const char* name; const char* cls; };

inline constexpr LegacyEntry kLegacyMap[] = {
    {"Grayscale", "CameraFilterPackLegacy_Color_GrayScale"},
    {"Sepia", "CameraFilterPackLegacy_Color_Sepia"},
    {"Invert", "CameraFilterPackLegacy_Color_Invert"},
    {"VHS", "CameraFilterPackLegacy_Real_VHS"},
    {"EightiesTV", "CameraFilterPackLegacy_TV_80"},
    {"FiftiesTV", "CameraFilterPackLegacy_TV_50"},
    {"Arcade", "CameraFilterPackLegacy_TV_ARCADE"},
    {"LED", "CameraFilterPackLegacy_TV_LED"},
    {"Rain", "CameraFilterPackLegacy_Atmosphere_Rain"},
    {"Blizzard", "CameraFilterPackLegacy_Blizzard"},
    {"PixelSnow", "CameraFilterPackLegacy_Atmosphere_Snow_8bits"},
    {"Compression", "CameraFilterPackLegacy_TV_CompressionFX"},
    {"Glitch", "CameraFilterPackLegacy_FX_Glitch1"},
    {"Pixelate", "CameraFilterPackLegacy_Pixel_Pixelisation"},
    {"Waves", "CameraFilterPackLegacy_Distortion_Wave_Horizontal"},
    {"Static", "CameraFilterPackLegacy_Noise_TV"},
    {"Grain", "CameraFilterPackLegacy_Film_Grain"},
    {"MotionBlur", "CameraMotionBlur"},
    {"Fisheye", "CameraFilterPackLegacy_Distortion_FishEye"},
    {"Aberration", "CameraFilterPackLegacy_Color_Chromatic_Aberration"},
    {"Drawing", "CameraFilterPackLegacy_Drawing_Paper"},
    {"Neon", "CameraFilterPackLegacy_Edge_Neon"},
    {"Handheld", "CameraFilterPackLegacy_FX_8bits_gb"},
    {"NightVision", "CameraFilterPackLegacy_Oculus_NightVision1"},
    {"Funk", "CameraFilterPackLegacy_FX_Funk"},
    {"Tunnel", "PolarScreen"},
    {"Weird3D", "CameraFilterPackLegacy_TV_Video3D"},
    {"Blur", "CameraFilterPackLegacy_Blur_Blurry"},
    {"BlurFocus", "CameraFilterPackLegacy_Blur_Focus"},
    {"GaussianBlur", "CameraFilterPackLegacy_Blur_GaussianBlur"},
    {"HexagonBlack", "CameraFilterPackLegacy_FX_Hexagon_Black"},
    {"Posterize", "CameraFilterPackLegacy_TV_Posterize"},
    {"Sharpen", "CameraFilterPackLegacy_Sharpen_Sharpen"},
    {"Contrast", "CameraFilterPackLegacy_Color_Contrast"},
    {"EdgeBlackLine", "CameraFilterPackLegacy_Edge_BlackLine"},
    {"OilPaint", "CameraFilterPackLegacy_Pixelisation_OilPaint"},
    {"SuperDot", "CameraFilterPackLegacy_FX_superDot"},
    {"WaterDrop", "CameraFilterPackLegacy_AAA_WaterDrop"},
    {"LightWater", "CameraFilterPackLegacy_Light_Water2"},
    {"Petals", "FallingPetals"},
    {"PetalsInstant", "FallingPetals"},
};

enum Plane { kPlaneFg = 0, kPlaneBg = 1 };

inline constexpr int kDynamicBaseFg = 52;  // 首个高级滤镜追加位（51 = FallingPetals）
inline constexpr int kDynamicBaseBg = 13;  // 12 = ScreenOverlay

inline const Entry* table(Plane p, size_t& n) {
    if (p == kPlaneFg) { n = sizeof(kFg) / sizeof(kFg[0]); return kFg; }
    n = sizeof(kBg) / sizeof(kBg[0]);
    return kBg;
}

inline const Entry* find(Plane p, const char* cls) {
    if (cls == nullptr) return nullptr;
    size_t n = 0;
    const Entry* t = table(p, n);
    for (size_t i = 0; i < n; ++i) {
        if (std::strcmp(t[i].cls, cls) == 0) return &t[i];
    }
    return nullptr;
}

// 组件类名 → 原版链序号；不在表里返回 0（= 只可能是还没登记的动态段组件）。
inline int slot_of(Plane p, const char* cls) {
    const Entry* e = find(p, cls);
    return e ? e->slot : 0;
}

// 谱面 legacy filter 名 → 组件类名；未知返回 nullptr。
inline const char* legacy_class(const char* filter_name) {
    if (filter_name == nullptr) return nullptr;
    for (const auto& m : kLegacyMap) {
        if (std::strcmp(m.name, filter_name) == 0) return m.cls;
    }
    return nullptr;
}

// 回采型（B 段）组件名单：它们必须吃到"上游链结果"，单 PS 内位移段读不到刚写的靶，
// 所以只要有一支启用就必须切成两段 pass。新登记的回采型滤镜只许加在这里。
inline constexpr const char* kSplitClasses[] = {
    "CameraFilterPack_TV_ARCADE",        // 6.176：Arcade 抬亮后才做 bloom
    "CameraFilterPack_TV_Chromatical2",  // 6.453：B 段回采
    "CameraFilterPack_Distortion_Dream2",// 6.453：B 段位移
};

// 该组件是否"必须独立 pass"才能读到上游结果（回采型）。
inline bool is_split_type(const char* cls) {
    if (cls == nullptr) return false;
    for (const char* c : kSplitClasses) {
        if (std::strcmp(c, cls) == 0) return true;
    }
    return false;
}

// 本帧是否需要切成两段：只要有一支启用中的回采型滤镜就切。
// 传进来的对子必须是"组件类名 + 本帧开关"，顺序无关。
inline bool needs_split(std::initializer_list<std::pair<const char*, bool>> active) {
    for (const auto& a : active) {
        if (a.second && is_split_type(a.first)) return true;
    }
    return false;
}

// 动态段：模拟原版"加载期 AddComponent 追加到末尾"。按谱面 actions 文件顺序 ensure 即可。
class Chain {
public:
    explicit Chain(Plane p) : plane_(p), next_((p == kPlaneFg) ? kDynamicBaseFg : kDynamicBaseBg) {}

    // 首现追加，返回它的 slot；已存在返回原 slot。
    int ensure(const char* cls) {
        if (cls == nullptr) return 0;
        const int s = slot_of(plane_, cls);
        if (s != 0) return s;
        for (const auto& d : dyn_) {
            if (std::strcmp(d.cls, cls) == 0) return d.slot;
        }
        dyn_.push_back({cls, next_, 0u});
        return next_++;
    }

    int dynamic_count() const { return next_ - ((plane_ == kPlaneFg) ? kDynamicBaseFg : kDynamicBaseBg); }

    // 整条链（固定段 + 动态段）按 slot 升序，写进 out。
    void order(std::vector<Entry>& out) const {
        size_t n = 0;
        const Entry* t = table(plane_, n);
        out.assign(t, t + n);
        out.insert(out.end(), dyn_.begin(), dyn_.end());
    }

private:
    Plane plane_;
    int next_ = 0;
    std::vector<Entry> dyn_;
};

}  // namespace filter_order

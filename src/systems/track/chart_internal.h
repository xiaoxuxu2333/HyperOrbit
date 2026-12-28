// systems/track/chart_internal.h — chart 解析内部的共享声明（6.665 拆分）
//
// 归属：只有 chart 解析这一条线用（chart.cpp / chart_util.cpp / chart_filter_map.cpp）。
//   对外仍然是 chart.h 那几个入口（load_or_build_chart / build_tile_blocks），本文件不外泄。
// 为什么有这一层：chart.cpp 原本 5077 行、一个匿名 namespace 塞着解析辅助 + 一根 ~4000 行的
//   load_or_build_chart。拆开时这些辅助从「匿名 namespace」提到全局并在此声明——
//   语义不变（仍是单 TU 私有实现），只是链接可见性从 internal 变成 external。
#pragma once

#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

#include "systems/track/chart.h"

inline constexpr double PI = 3.14159265358979323846;

// ---- 日志与文件 IO（chart_util.cpp）----
double load_now_ms();
void load_log(const char* fmt, ...);

#ifdef _WIN32
std::wstring utf8_to_wide(const std::string& s);
FILE* open_utf8(const std::string& path, const wchar_t* mode);
#else
FILE* open_utf8(const std::string& path, const char* mode);
#endif

bool get_file_info(const std::string& path, uint64_t& size_out, uint64_t& mtime_out);

// ---- 渐变键（Gradient 事件）----
struct GradAlphaKey {
    double t;
    double a;
};

struct GradColorKey {
    double t;
    double r, g, b;
};

double integrate_alpha_keys(std::vector<GradAlphaKey>& keys);
void integrate_color_keys(std::vector<GradColorKey>& keys, uint32_t& col_inout);

// ---- 枚举字符串（chart_util.cpp）----
CamRelativeTo parse_rel_to(std::string_view s);
TrackStyle parse_track_style(std::string_view s);
uint8_t parse_track_color_type(std::string_view s);
uint8_t parse_anim_type(std::string_view s);
uint8_t parse_floor_icon(const std::string& s);
int hit_sound_index(const std::string& s);

inline constexpr int HITSOUND_COUNT = 28;

// ---- 路径字符（chart_util.cpp）----
bool try_path_char_to_angle(char c, double& out_angle);
double path_char_rel_delta(char c);

// ---- 标签（chart_util.cpp）----
bool has_tag_token(std::string_view tag_str, std::string_view target);

// 按 floor 升序比较（任何带 `floor` 成员的原始事件/运行时事件通用）
//   写成函数对象而不是函数模板：`std::sort(..., cmp_floor)` 需要能被推导出比较器类型，
//   函数模板名无法参与重载推导。
struct FloorLess {
    template <class T>
    bool operator()(const T& a, const T& b) const { return a.floor < b.floor; }
};
inline constexpr FloorLess cmp_floor{};

// ---- 滤镜名 → FilterType（chart_filter_map.cpp；353 行映射表）----
FilterType parse_filter_type(std::string_view s);

// ---- 原始事件 → 运行时结构（chart_events.cpp，另见 chart_raw.h 的引用视图）----
struct ChartRawEvents;
void chart_build_runtime_events(Chart& out, const ChartRawEvents& raws, double pitch_mul);

// 6.744：按原版 scnGame.cs:993-1012 的九槽（缺键→schema 默认 "NONE"、六槽 NullIfEmptyConditionalTag 兜底）
//   建 Chart::cond_owned。供 chart.cpp 在 RepeatEvents 展开前调用（展开要查"是否已被收编"）。
namespace ho::parse { struct RawCondEv; }
void chart_build_cond_owned(Chart& out, const std::vector<ho::parse::RawCondEv>& raw_conds);

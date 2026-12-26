// systems/input/keyviewer.h — 按键可视化的状态与绘制入口。
#pragma once

#include <array>
#include <cstdint>
#include <deque>
#include <vector>
#include "systems/track/chart.h"

constexpr int KV_MAX_KEYS = 68;

enum class RollStyle : uint8_t {
    Inward = 0,
    Outward = 1,
    Forward = 2,
    Reverse = 3,
};

enum class HitPattern : uint8_t {
    Single = 0,
    Double = 1,
    Triple = 2,
    Quad = 3,
    Roll = 4,
    ChordRoll = 5,
    Triplet = 6,
    Hold = 7,
};

struct PlannedHit {
    uint8_t key_idx = 0xFF;     // 0xFF means no key press (e.g., tile 0 or midspin)
    uint8_t pattern = 0;        // HitPattern
    uint16_t hold_ms = 36;      // Actual hold duration in milliseconds
};

struct WaterfallBar {
    int key_idx = 0;
    double start_px = 0.0;
    double end_px = 0.0;
    bool active = false;
};

struct HitErrorTick {
    double err_ms = 0.0;
    double time_sec = 0.0;
};

class AutoPlayKeyViewer {
public:
    AutoPlayKeyViewer();

    void init(const Chart& chart);
    void reset();
    void update(const Chart& chart, size_t cur_tile, int64_t t_ns, double dt_sec, double cur_bpm);

    int active_keys() const { return active_keys_; }
    double max_bpm() const { return max_bpm_; }
    double scroll_px() const { return scroll_px_; }
    double scroll_speed() const { return scroll_speed_; }

    const char* key_label(int idx) const;
    uint64_t key_count(int idx) const { return counts_[idx]; }
    bool key_pressed(int idx) const { return pressed_[idx]; }
    uint64_t total_hits() const { return total_hits_; }
    double kps() const { return kps_; }
    double last_hit_sec() const { return last_hit_sec_; }
    double last_err_ms() const { return last_err_ms_; }
    double avg_abs_err_ms() const { return avg_abs_err_ms_; }
    const std::vector<WaterfallBar>& waterfall_bars() const { return bars_; }
    const std::deque<HitErrorTick>& error_ticks() const { return error_ticks_; }

private:
    int pick_next_key(double t_sec);
    void trigger_visual_press(int key_idx, double t_sec, double start_px, double hold_sec);
    int choose_key_count(const Chart& chart, const std::vector<size_t>& hit_tiles) const;
    void build_plan(const Chart& chart);
    void recompute_counts_up_to(size_t cur_tile);

    int active_keys_ = 8;
    double max_bpm_ = 100.0;
    std::array<const char*, KV_MAX_KEYS> labels_{};
    std::vector<int> left_hand_;  // inside-out: index -> pinky
    std::vector<int> right_hand_; // inside-out: index -> pinky
    bool next_right_hand_ = false;
    RollStyle roll_style_ = RollStyle::Inward;
    bool main_right_hand_ = true;
    int roll_finger_pos_ = 0;
    bool roll_hand_right_ = true;

    std::vector<PlannedHit> plan_;

    std::array<uint64_t, KV_MAX_KEYS> counts_{};
    std::array<bool, KV_MAX_KEYS> pressed_{};
    std::array<double, KV_MAX_KEYS> release_sec_{};
    std::array<double, KV_MAX_KEYS> ready_sec_{};

    std::vector<WaterfallBar> bars_;
    std::deque<std::pair<double, uint64_t>> kps_window_;
    std::deque<HitErrorTick> error_ticks_;

    uint64_t total_hits_ = 0;
    size_t last_tile_idx_ = 0;
    double kps_ = 0.0;
    double last_hit_sec_ = -10.0;
    double last_err_ms_ = 0.0;
    double avg_abs_err_ms_ = 0.0;
    double scroll_px_ = 0.0;
    double scroll_speed_ = 180.0;
};

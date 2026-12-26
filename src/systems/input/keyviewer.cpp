// systems/input/keyviewer.cpp — 按键可视化（KPS/按键轨道绘制），只读不改判定。
#include "systems/input/keyviewer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include "config.h"

namespace {

// 34 Left-hand keys (inner -> outer: home -> top -> bottom -> number -> mod)
constexpr const char* kLeftPool[34] = {
    "F", "D", "S", "A", "G",
    "R", "E", "W", "Q", "T",
    "V", "C", "X", "Z", "B",
    "4", "3", "2", "1", "5",
    "`", "Sp", "LS", "LC", "6",
    "N1", "N2", "N3", "N4", "N5",
    "N0", "<", "v", "N6"
};

// 34 Right-hand keys (inner -> outer: home -> top -> bottom -> number -> mod -> arrows -> numpad)
constexpr const char* kRightPool[34] = {
    "J", "K", "L", ";", "H",
    "U", "I", "O", "P", "Y",
    "M", ",", ".", "/", "N",
    "7", "8", "9", "0", "-",
    "'", "[", "]", "\\", "=",
    "RS", "RC", "En", "Bs", ">",
    "^", "N7", "N8", "N9"
};

constexpr int kValidKeyCounts[] = {2, 4, 6, 8, 12, 16, 24, 36, 48, 68};

bool is_valid_key_count(int n) {
    for (int v : kValidKeyCounts) {
        if (v == n) return true;
    }
    return false;
}

const char* pattern_name(uint8_t p) {
    switch (static_cast<HitPattern>(p)) {
        case HitPattern::Single:    return "Single";
        case HitPattern::Double:    return "Double";
        case HitPattern::Triple:    return "Triple";
        case HitPattern::Quad:      return "Quad";
        case HitPattern::Roll:      return "Roll";
        case HitPattern::ChordRoll: return "ChordRoll";
        case HitPattern::Triplet:   return "Triplet";
        case HitPattern::Hold:      return "Hold";
    }
    return "?";
}

double base_beat_sec(double abs_bpm) {
    if (abs_bpm <= 1e-3) return 0.4;
    double b = abs_bpm;
    while (b > 240.0) b *= 0.5;
    while (b < 120.0) b *= 2.0;
    return 60.0 / b;
}

int parse_kv_keys_env() {
    const char* s = EngineConfig::get().raw("HYPERORBIT_KV_KEYS");
    if (!s || !*s) return 0;
    int v = std::atoi(s);
    return is_valid_key_count(v) ? v : 0;
}

RollStyle parse_roll_style_env() {
    const char* s = EngineConfig::get().raw("HYPERORBIT_KV_STYLE");
    if (!s || !*s) return RollStyle::Inward;
    if (std::strcmp(s, "outward") == 0) return RollStyle::Outward;
    if (std::strcmp(s, "forward") == 0) return RollStyle::Forward;
    if (std::strcmp(s, "reverse") == 0) return RollStyle::Reverse;
    return RollStyle::Inward;
}

bool parse_main_hand_env() {
    const char* s = EngineConfig::get().raw("HYPERORBIT_KV_MAINHAND");
    if (s && std::strcmp(s, "left") == 0) return false;
    return true;
}

} // namespace

AutoPlayKeyViewer::AutoPlayKeyViewer() {
    labels_.fill("");
    // Default 8-key layout: A S D F J K L ;
    const char* def8[8] = {"A", "S", "D", "F", "J", "K", "L", ";"};
    for (int i = 0; i < 8; ++i) labels_[i] = def8[i];
    left_hand_ = {3, 2, 1, 0};
    right_hand_ = {4, 5, 6, 7};
    reset();
}

int AutoPlayKeyViewer::choose_key_count(const Chart& chart, const std::vector<size_t>& hit_tiles) const {
    if (int forced = parse_kv_keys_env(); forced > 0) {
        return forced;
    }
    if (hit_tiles.empty()) {
        return 2;
    }

    // 1) Sustained 250ms sliding-window KPS (require >= 4 hits in window to avoid isolated 2-note pseudo-doubles)
    std::vector<double> win_kps_samples;
    win_kps_samples.reserve(hit_tiles.size());
    size_t left = 0;
    for (size_t right = 0; right < hit_tiles.size(); ++right) {
        const double tr = static_cast<double>(chart.tiles[hit_tiles[right]].t_ns) / 1e9;
        while (left < right && (tr - static_cast<double>(chart.tiles[hit_tiles[left]].t_ns) / 1e9) > 0.25) {
            ++left;
        }
        const size_t cnt = right - left + 1;
        if (cnt >= 4) {
            win_kps_samples.push_back(static_cast<double>(cnt - 1) / 0.25);
        }
    }

    double sustained_kps = 0.0;
    if (!win_kps_samples.empty()) {
        std::sort(win_kps_samples.begin(), win_kps_samples.end());
        size_t idx = static_cast<size_t>(std::floor(static_cast<double>(win_kps_samples.size() - 1) * 0.995));
        sustained_kps = win_kps_samples[idx];
    } else {
        // Short chart or sparse hits: fallback to peak pairwise KPS capped at reasonable level
        for (size_t i = 1; i < hit_tiles.size(); ++i) {
            double dt_s = static_cast<double>(chart.tiles[hit_tiles[i]].t_ns - chart.tiles[hit_tiles[i - 1]].t_ns) / 1e9;
            if (dt_s > 1e-4) {
                sustained_kps = std::max(sustained_kps, std::min(1.0 / dt_s, 12.0));
            }
        }
    }

    // 2) Maximum pseudo-chord cluster size (consecutive hits with dt <= 48ms, capped at 4)
    int max_cluster = 1;
    int cur_cluster = 1;
    for (size_t i = 1; i < hit_tiles.size(); ++i) {
        double dt_s = static_cast<double>(chart.tiles[hit_tiles[i]].t_ns - chart.tiles[hit_tiles[i - 1]].t_ns) / 1e9;
        if (dt_s <= 0.048) {
            cur_cluster = std::min(4, cur_cluster + 1);
            max_cluster = std::max(max_cluster, cur_cluster);
        } else {
            cur_cluster = 1;
        }
    }

    if (sustained_kps <= 13.0 && max_cluster <= 1) return 2;
    if (sustained_kps <= 22.0 && max_cluster <= 2) return 4;
    if (sustained_kps <= 32.0 && max_cluster <= 3) return 6;
    if (sustained_kps <= 48.0 && max_cluster <= 4) return 8;
    if (sustained_kps <= 72.0) return 12;
    if (sustained_kps <= 105.0) return 16;
    if (sustained_kps <= 160.0) return 24;
    if (sustained_kps <= 280.0) return 36;
    if (sustained_kps <= 500.0) return 48;
    return 68;
}

void AutoPlayKeyViewer::init(const Chart& chart) {
    max_bpm_ = std::abs(chart.settings.bpm);
    for (const auto& t : chart.tiles) {
        double b = std::abs(t.bpm);
        if (b > max_bpm_) max_bpm_ = b;
    }

    roll_style_ = parse_roll_style_env();
    main_right_hand_ = parse_main_hand_env();

    std::vector<size_t> hit_tiles;
    const size_t play_n = chart.playable();
    if (play_n > 1) {
        hit_tiles.reserve(play_n - 1);
        for (size_t i = 1; i < play_n; ++i) {
            if (!chart.tiles[i].is_midspin) {
                hit_tiles.push_back(i);
            }
        }
    }

    active_keys_ = choose_key_count(chart, hit_tiles);

    labels_.fill("");
    left_hand_.clear();
    right_hand_.clear();
    int half = active_keys_ / 2;

    if (active_keys_ == 12) {
        // Real 12-key layout: A S D F C V | N M J K L ;
        const char* l12[6] = {"A", "S", "D", "F", "C", "V"};
        const char* r12[6] = {"N", "M", "J", "K", "L", ";"};
        for (int i = 0; i < 6; ++i) {
            labels_[i] = l12[i];
            left_hand_.push_back(5 - i);
            labels_[6 + i] = r12[i];
            right_hand_.push_back(6 + i);
        }
    } else if (active_keys_ == 16) {
        // Real 16-key layout: Z X A S D F C V | N M J K L ; , .
        const char* l16[8] = {"Z", "X", "A", "S", "D", "F", "C", "V"};
        const char* r16[8] = {"N", "M", "J", "K", "L", ";", ",", "."};
        for (int i = 0; i < 8; ++i) {
            labels_[i] = l16[i];
            left_hand_.push_back(7 - i);
            labels_[8 + i] = r16[i];
            right_hand_.push_back(8 + i);
        }
    } else {
        // Left half arranged outer->inner on left side; right half inner->outer on right side
        for (int i = 0; i < half; ++i) {
            labels_[i] = kLeftPool[half - 1 - i];
            left_hand_.push_back(half - 1 - i);
        }
        for (int i = 0; i < half; ++i) {
            labels_[half + i] = kRightPool[i];
            right_hand_.push_back(half + i);
        }
    }

    plan_.clear();
    if (play_n <= 2000000) {
        build_plan(chart);
    }

    reset();
}

void AutoPlayKeyViewer::build_plan(const Chart& chart) {
    const size_t play_n = chart.playable();
    plan_.assign(play_n, PlannedHit{});
    if (play_n <= 1) return;

    std::vector<size_t> hits;
    hits.reserve(play_n - 1);
    for (size_t i = 1; i < play_n; ++i) {
        if (!chart.tiles[i].is_midspin) {
            hits.push_back(i);
        }
    }
    const size_t M = hits.size();
    if (M == 0) return;

    const int half = std::max(1, active_keys_ / 2);
    auto hand_vec = [&](bool right) -> const std::vector<int>& {
        return right ? right_hand_ : left_hand_;
    };

    std::array<double, KV_MAX_KEYS> busy_until{};
    busy_until.fill(-1.0);

    auto pick_free_finger = [&](bool right, int pref_finger_idx, double t_sec) -> int {
        const auto& hand = hand_vec(right);
        if (hand.empty()) return 0;
        int clamped = std::clamp(pref_finger_idx, 0, static_cast<int>(hand.size()) - 1);
        int pref_k = hand[clamped];
        if (t_sec >= busy_until[pref_k]) {
            return pref_k;
        }
        int best = pref_k;
        double earliest = busy_until[best];
        for (int k : hand) {
            if (t_sec >= busy_until[k]) {
                return k;
            }
            if (busy_until[k] < earliest) {
                earliest = busy_until[k];
                best = k;
            }
        }
        return best;
    };

    auto hit_time = [&](size_t hi) -> double {
        return static_cast<double>(chart.tiles[hits[hi]].t_ns) / 1e9;
    };

    auto hit_dt = [&](size_t hi) -> double {
        if (hi + 1 >= M) return 0.25;
        double dt = hit_time(hi + 1) - hit_time(hi);
        return std::max(0.0, dt);
    };

    auto is_hold_tile = [&](size_t ti) -> bool {
        return chart.tiles[ti].hold_length >= 0 && (ti + 1) < chart.tiles.size();
    };

    auto compute_hold_ms = [&](size_t hi, double dt_next_s, HitPattern pat, bool is_chord) -> uint16_t {
        size_t ti = hits[hi];
        if (is_hold_tile(ti)) {
            double h_ms = static_cast<double>(chart.tiles[ti + 1].t_ns - chart.tiles[ti].t_ns) / 1e6;
            int clamped = std::clamp(static_cast<int>(std::llround(h_ms)), 30, 60000);
            return static_cast<uint16_t>(clamped);
        }
        double h_sec;
        if (is_chord) {
            h_sec = std::clamp(std::min(dt_next_s * 0.50, 0.032), 0.018, 0.032);
        } else if (pat == HitPattern::Roll) {
            h_sec = std::clamp(dt_next_s * 0.72, 0.022, 0.042);
        } else {
            h_sec = std::clamp(dt_next_s * 0.45, 0.028, 0.052);
        }
        return static_cast<uint16_t>(std::clamp(static_cast<int>(std::llround(h_sec * 1000.0)), 18, 52));
    };

    auto emit_hit = [&](size_t hi, int key_idx, HitPattern pat, bool is_chord) {
        size_t ti = hits[hi];
        double t_s = hit_time(hi);
        double dt_next = hit_dt(hi);
        uint16_t h_ms = compute_hold_ms(hi, dt_next, pat, is_chord);
        if (is_hold_tile(ti)) {
            pat = HitPattern::Hold;
        }
        plan_[ti].key_idx = static_cast<uint8_t>(std::clamp(key_idx, 0, KV_MAX_KEYS - 1));
        plan_[ti].pattern = static_cast<uint8_t>(pat);
        plan_[ti].hold_ms = h_ms;
        busy_until[key_idx] = std::max(busy_until[key_idx], t_s + static_cast<double>(h_ms) / 1000.0 + 0.008);
    };

    bool cur_right = main_right_hand_;
    size_t p = 0;
    while (p < M) {
        const size_t ti = hits[p];
        const double t_s = hit_time(p);
        const double dt_prev = (p > 0) ? (t_s - hit_time(p - 1)) : 1.0;
        const double beat_s = base_beat_sec(std::abs(chart.tiles[ti].bpm));

        // Reset to main hand on phrase boundary / long pause
        if (p == 0 || dt_prev > std::max(0.32, beat_s * 1.30)) {
            cur_right = main_right_hand_;
        }

        // 1) ChordRoll detection: >= 2 consecutive pairs of (dt_in <= 55ms, 42ms <= dt_gap <= 160ms)
        if (p + 3 < M) {
            double d0 = hit_dt(p);
            double d1 = hit_dt(p + 1);
            double d2 = hit_dt(p + 2);
            if (d0 <= 0.055 && d1 >= 0.042 && d1 <= 0.160 && d1 > d0 * 1.35 && d2 <= 0.055) {
                size_t pairs = 2;
                while (p + pairs * 2 + 1 < M) {
                    double dg = hit_dt(p + pairs * 2 - 1);
                    double di = hit_dt(p + pairs * 2);
                    if (dg >= 0.042 && dg <= 0.160 && dg > di * 1.35 && di <= 0.055) {
                        ++pairs;
                    } else {
                        break;
                    }
                }
                bool hand_r = cur_right;
                for (size_t pr = 0; pr < pairs; ++pr) {
                    int f_outer = 1;
                    int f_inner = 0;
                    if (half >= 4) {
                        // Alternate outer pair (3,2) and inner pair (1,0) on the same hand, then switch hand
                        bool use_outer_pair = ((pr % 2) == 0);
                        f_outer = use_outer_pair ? 3 : 1;
                        f_inner = use_outer_pair ? 2 : 0;
                        if (pr > 0 && (pr % 2) == 0) {
                            hand_r = !hand_r;
                        }
                    } else {
                        if (pr > 0) hand_r = !hand_r;
                    }
                    double t0 = hit_time(p + pr * 2);
                    double t1 = hit_time(p + pr * 2 + 1);
                    int k0 = pick_free_finger(hand_r, f_outer, t0);
                    emit_hit(p + pr * 2, k0, HitPattern::ChordRoll, true);
                    int k1 = pick_free_finger(hand_r, f_inner, t1);
                    emit_hit(p + pr * 2 + 1, k1, HitPattern::ChordRoll, true);
                }
                cur_right = !hand_r;
                p += pairs * 2;
                continue;
            }
        }

        // 2) Continuous Roll detection (>= 4 consecutive hits with dt < 88ms, not just a single ultra-tight cluster)
        if (p + 3 < M) {
            double d0 = hit_dt(p);
            double d1 = hit_dt(p + 1);
            double d2 = hit_dt(p + 2);
            bool all_ultra_tight = (d0 < 0.025 && d1 < 0.025 && d2 < 0.025 && (p + 3 >= M || hit_dt(p + 3) >= 0.088));
            if (d0 < 0.088 && d1 < 0.088 && d2 < 0.088 && !all_ultra_tight) {
                size_t end_p = p + 3;
                double sum_dt = d0 + d1 + d2;
                size_t cnt_dt = 3;
                while (end_p < M - 1) {
                    double dn = hit_dt(end_p);
                    double avg_dt = sum_dt / static_cast<double>(cnt_dt);
                    if (dn >= 0.095 || (dn > avg_dt * 1.9 && dn >= 0.068)) {
                        break;
                    }
                    sum_dt += dn;
                    ++cnt_dt;
                    ++end_p;
                }
                // Include final note of the roll run
                ++end_p;
                if (end_p > M) end_p = M;

                // Compute representative interval excluding embedded pseudo-doubles
                double raw_avg = sum_dt / static_cast<double>(std::max<size_t>(1, cnt_dt));
                double filt_sum = 0.0;
                size_t filt_cnt = 0;
                for (size_t q = p; q + 1 < end_p; ++q) {
                    double dq = hit_dt(q);
                    if (dq >= raw_avg * 0.52) {
                        filt_sum += dq;
                        ++filt_cnt;
                    }
                }
                double seg_dt = (filt_cnt > 0) ? (filt_sum / static_cast<double>(filt_cnt)) : raw_avg;

                int k_per_hand = 2;
                if (seg_dt >= 0.038) {
                    k_per_hand = std::min(half, 2);
                } else if (seg_dt >= 0.028) {
                    k_per_hand = std::min(half, 3);
                } else if (seg_dt >= 0.018) {
                    k_per_hand = std::min(half, 4);
                } else {
                    k_per_hand = half;
                }
                k_per_hand = std::max(1, k_per_hand);

                struct RollSlot {
                    bool right;
                    int finger;
                };
                std::vector<RollSlot> seq;
                seq.reserve(static_cast<size_t>(k_per_hand) * 2);

                if (roll_style_ == RollStyle::Inward) {
                    for (int f = k_per_hand - 1; f >= 0; --f) seq.push_back({cur_right, f});
                    for (int f = k_per_hand - 1; f >= 0; --f) seq.push_back({!cur_right, f});
                } else if (roll_style_ == RollStyle::Outward) {
                    for (int f = 0; f < k_per_hand; ++f) seq.push_back({cur_right, f});
                    for (int f = 0; f < k_per_hand; ++f) seq.push_back({!cur_right, f});
                } else if (roll_style_ == RollStyle::Forward) {
                    for (int f = k_per_hand - 1; f >= 0; --f) seq.push_back({false, f});
                    for (int f = 0; f < k_per_hand; ++f) seq.push_back({true, f});
                } else {
                    for (int f = k_per_hand - 1; f >= 0; --f) seq.push_back({true, f});
                    for (int f = 0; f < k_per_hand; ++f) seq.push_back({false, f});
                }

                size_t slot_idx = 0;
                bool last_hand = cur_right;
                size_t q = p;
                while (q < end_p) {
                    const RollSlot& sl = seq[slot_idx];
                    double tq = hit_time(q);

                    // Embedded pseudo-double inside roll (hand control & 3-note corner turns)
                    if (q + 1 < end_p) {
                        double dq = hit_dt(q);
                        if (dq < seg_dt * 0.55 && dq <= 0.045 && half >= 2) {
                            // 4-key inward roll corner turn: 3-note inward roll (ring -> middle -> index) on same hand
                            if (k_per_hand == 2 && roll_style_ == RollStyle::Inward && half >= 3 &&
                                sl.finger == 1 && q + 2 < end_p) {
                                int k2 = pick_free_finger(sl.right, 2, tq);
                                int k1 = pick_free_finger(sl.right, 1, hit_time(q + 1));
                                int k0 = pick_free_finger(sl.right, 0, hit_time(q + 2));
                                emit_hit(q, k2, HitPattern::Roll, false);
                                emit_hit(q + 1, k1, HitPattern::Roll, false);
                                emit_hit(q + 2, k0, HitPattern::Roll, false);
                                last_hand = sl.right;
                                slot_idx = (slot_idx + 2) % seq.size();
                                q += 3;
                                continue;
                            }

                            int key_q = pick_free_finger(sl.right, sl.finger, tq);
                            emit_hit(q, key_q, HitPattern::Roll, false);
                            last_hand = sl.right;

                            double tq1 = hit_time(q + 1);
                            // Always prefer adjacent finger (outer neighbor first, else inner neighbor)
                            int adj_f = (sl.finger + 1 < half) ? (sl.finger + 1) : std::max(0, sl.finger - 1);
                            int key_q1 = pick_free_finger(sl.right, adj_f, tq1);
                            if (key_q1 == key_q) {
                                int alt_f = (sl.finger > 0) ? (sl.finger - 1) : std::min(half - 1, sl.finger + 1);
                                key_q1 = pick_free_finger(sl.right, alt_f, tq1);
                            }
                            emit_hit(q + 1, key_q1, HitPattern::Double, true);
                            slot_idx = (slot_idx + 1) % seq.size();
                            q += 2;
                            continue;
                        }
                    }

                    int key_q = pick_free_finger(sl.right, sl.finger, tq);
                    emit_hit(q, key_q, HitPattern::Roll, false);
                    last_hand = sl.right;

                    slot_idx = (slot_idx + 1) % seq.size();
                    ++q;
                }

                cur_right = !last_hand;
                p = end_p;
                continue;
            }
        }

        // 3) Isolated Pseudo-Double / Triple / Quad (same hand outer -> inner, flip hand once after cluster)
        {
            double thresh = std::min(0.055, beat_s * 0.28);
            int max_c = std::min(4, half);
            int c = 1;
            while (c < max_c && (p + static_cast<size_t>(c)) < M) {
                if (hit_dt(p + static_cast<size_t>(c) - 1) <= thresh) {
                    ++c;
                } else {
                    break;
                }
            }
            bool matched_cluster = false;
            if (c >= 2) {
                double first_dt = hit_dt(p);
                double after_dt = (p + static_cast<size_t>(c) < M) ? hit_dt(p + static_cast<size_t>(c) - 1) : 1.0;
                if (p + static_cast<size_t>(c) >= M || after_dt > first_dt * 1.6) {
                    matched_cluster = true;
                }
            } else if (p + 1 < M && half >= 2) {
                // Relative right-angle pseudo-double: d0 <= 95ms and surrounded by >= 1.55x slower intervals
                double d0 = hit_dt(p);
                double d_after = (p + 2 < M) ? hit_dt(p + 1) : 1.0;
                if (d0 <= 0.095 && dt_prev >= d0 * 1.55 && d_after >= d0 * 1.55) {
                    c = 2;
                    matched_cluster = true;
                }
            }
            if (matched_cluster) {
                HitPattern cpat = (c == 2) ? HitPattern::Double : ((c == 3) ? HitPattern::Triple : HitPattern::Quad);
                for (int idx = 0; idx < c; ++idx) {
                    int finger = c - 1 - idx; // outer -> inner (e.g., D->F or K->J)
                    double tc = hit_time(p + static_cast<size_t>(idx));
                    int k = pick_free_finger(cur_right, finger, tc);
                    emit_hit(p + static_cast<size_t>(idx), k, cpat, true);
                }
                cur_right = !cur_right;
                p += static_cast<size_t>(c);
                continue;
            }
        }

        // 4) Triplet (medium-speed 3-note group)
        if (p + 2 < M) {
            double dt0 = hit_dt(p);
            double dt1 = hit_dt(p + 1);
            double dt2 = (p + 3 < M) ? hit_dt(p + 2) : dt0 * 2.0;
            bool equal_pair = (dt0 >= 0.055 && dt0 <= 0.145 && std::abs(dt1 - dt0) <= dt0 * 0.18);
            bool triplet_ratio = (std::abs(dt0 - beat_s / 3.0) <= beat_s * 0.08) ||
                                 (dt_prev >= dt0 * 1.35 || dt2 >= dt0 * 1.35);
            if (equal_pair && triplet_ratio) {
                if (dt0 < 0.095 && half >= 2) {
                    // 3-finger group: cur_hand index -> other_hand middle -> other_hand index
                    int k0 = pick_free_finger(cur_right, 0, hit_time(p));
                    int k1 = pick_free_finger(!cur_right, 1, hit_time(p + 1));
                    int k2 = pick_free_finger(!cur_right, 0, hit_time(p + 2));
                    emit_hit(p, k0, HitPattern::Triplet, false);
                    emit_hit(p + 1, k1, HitPattern::Triplet, false);
                    emit_hit(p + 2, k2, HitPattern::Triplet, false);
                    cur_right = !cur_right;
                } else {
                    for (int j = 0; j < 3; ++j) {
                        int kj = pick_free_finger(cur_right, 0, hit_time(p + static_cast<size_t>(j)));
                        emit_hit(p + static_cast<size_t>(j), kj, HitPattern::Triplet, false);
                        cur_right = !cur_right;
                    }
                }
                p += 3;
                continue;
            }
        }

        // 5) Regular Single / Hold alternation
        {
            bool use_right = cur_right;
            const auto& cur_vec = hand_vec(use_right);
            if (!cur_vec.empty() && t_s < busy_until[cur_vec[0]]) {
                const auto& other_vec = hand_vec(!use_right);
                if (!other_vec.empty() && t_s >= busy_until[other_vec[0]]) {
                    use_right = !use_right;
                }
            }
            int k = pick_free_finger(use_right, 0, t_s);
            emit_hit(p, k, HitPattern::Single, false);
            cur_right = !use_right;
            ++p;
        }
    }

    if (EngineConfig::get().raw("HYPERORBIT_KV_TRACE")) {
        std::fprintf(stderr, "[KVPlan] active_keys=%d tiles=%zu hits=%zu style=%d main=%s\n",
                     active_keys_, play_n, M, static_cast<int>(roll_style_),
                     main_right_hand_ ? "right" : "left");
        size_t printed = 0;
        for (size_t i = 0; i < M && printed < 60; ++i) {
            size_t ti = hits[i];
            const PlannedHit& ph = plan_[ti];
            double dt_ms = (i + 1 < M)
                ? static_cast<double>(chart.tiles[hits[i + 1]].t_ns - chart.tiles[ti].t_ns) / 1e6
                : 0.0;
            std::fprintf(stderr, "  #%zu tile=%zu t=%.3fs dt=%.1fms pat=%s key=%s hold=%ums\n",
                         printed, ti, static_cast<double>(chart.tiles[ti].t_ns) / 1e9,
                         dt_ms, pattern_name(ph.pattern), key_label(ph.key_idx), ph.hold_ms);
            ++printed;
        }
    }
}

void AutoPlayKeyViewer::recompute_counts_up_to(size_t cur_tile) {
    counts_.fill(0);
    total_hits_ = 0;
    if (!plan_.empty()) {
        const size_t limit = std::min(cur_tile + 1, plan_.size());
        for (size_t i = 1; i < limit; ++i) {
            uint8_t k = plan_[i].key_idx;
            if (k != 0xFF && k < active_keys_) {
                counts_[k]++;
                total_hits_++;
            }
        }
    } else if (cur_tile > 0 && active_keys_ > 0) {
        total_hits_ = cur_tile;
        uint64_t per = cur_tile / static_cast<uint64_t>(active_keys_);
        uint64_t rem = cur_tile % static_cast<uint64_t>(active_keys_);
        for (int k = 0; k < active_keys_; ++k) {
            counts_[k] = per + (static_cast<uint64_t>(k) < rem ? 1ULL : 0ULL);
        }
    }
}

void AutoPlayKeyViewer::reset() {
    counts_.fill(0);
    pressed_.fill(false);
    release_sec_.fill(-1.0);
    ready_sec_.fill(-1.0);
    bars_.clear();
    kps_window_.clear();
    error_ticks_.clear();
    total_hits_ = 0;
    last_tile_idx_ = 0;
    next_right_hand_ = main_right_hand_;
    roll_finger_pos_ = 0;
    roll_hand_right_ = main_right_hand_;
    kps_ = 0.0;
    last_hit_sec_ = -10.0;
    last_err_ms_ = 0.0;
    avg_abs_err_ms_ = 0.0;
    scroll_px_ = 0.0;
    scroll_speed_ = 180.0;
}

const char* AutoPlayKeyViewer::key_label(int idx) const {
    if (idx < 0 || idx >= active_keys_) return "";
    return labels_[idx];
}

int AutoPlayKeyViewer::pick_next_key(double t_sec) {
    // Fallback online state machine used only for oversized charts (> 2M tiles)
    const auto& hand = next_right_hand_ ? right_hand_ : left_hand_;
    next_right_hand_ = !next_right_hand_;
    if (hand.empty()) return 0;

    for (int k : hand) {
        if (!pressed_[k] && t_sec >= ready_sec_[k]) {
            return k;
        }
    }

    int best = hand[0];
    double earliest = release_sec_[best];
    for (size_t i = 1; i < hand.size(); ++i) {
        int k = hand[i];
        if (release_sec_[k] < earliest) {
            earliest = release_sec_[k];
            best = k;
        }
    }
    return best;
}

void AutoPlayKeyViewer::trigger_visual_press(int key_idx, double t_sec, double start_px, double hold_sec) {
    // Enforce strict pixel gap >= 4 px from previous bar on the same key column
    for (auto it = bars_.rbegin(); it != bars_.rend(); ++it) {
        if (it->key_idx == key_idx) {
            double max_end = start_px - 4.0;
            if (it->active || it->end_px > max_end) {
                it->active = false;
                it->end_px = max_end;
            }
            if (it->end_px - it->start_px < 2.0) {
                bars_.erase(std::next(it).base());
            }
            break;
        }
    }

    pressed_[key_idx] = true;
    release_sec_[key_idx] = t_sec + hold_sec;
    ready_sec_[key_idx] = t_sec + hold_sec + 0.016;

    WaterfallBar bar{};
    bar.key_idx = key_idx;
    bar.start_px = start_px;
    bar.end_px = start_px;
    bar.active = true;
    bars_.push_back(bar);
}

void AutoPlayKeyViewer::update(const Chart& chart, size_t cur_tile, int64_t t_ns, double dt_sec, double cur_bpm) {
    double t_sec = t_ns / 1e9;

    // BPM-driven scroll speed (px/sec)
    scroll_speed_ = std::clamp(std::sqrt(std::max(1.0, std::abs(cur_bpm))) * 18.0, 160.0, 1200.0);
    double clamped_dt = std::clamp(dt_sec, 0.0, 0.05);
    scroll_px_ += scroll_speed_ * clamped_dt;

    // Handle backwards seek / restart (only on genuine seek > 100ms backwards)
    if (cur_tile < last_tile_idx_) {
        if ((last_hit_sec_ - t_sec) > 0.1) {
            pressed_.fill(false);
            release_sec_.fill(-1.0);
            ready_sec_.fill(-1.0);
            bars_.clear();
            kps_window_.clear();
            error_ticks_.clear();
            recompute_counts_up_to(cur_tile);
            last_tile_idx_ = cur_tile;
            kps_ = 0.0;
            last_hit_sec_ = -10.0;
            last_err_ms_ = 0.0;
            avg_abs_err_ms_ = 0.0;
        }
        return;
    }

    // Release expired keys and finalize their bar's end_px
    for (int k = 0; k < active_keys_; ++k) {
        if (pressed_[k] && t_sec >= release_sec_[k]) {
            pressed_[k] = false;
            for (auto it = bars_.rbegin(); it != bars_.rend(); ++it) {
                if (it->key_idx == k && it->active) {
                    it->active = false;
                    it->end_px = scroll_px_;
                    break;
                }
            }
        }
    }

    // Prune waterfall bars that scrolled past top (220 px)
    constexpr double kWaterfallMaxPx = 220.0;
    size_t write_idx = 0;
    for (size_t i = 0; i < bars_.size(); ++i) {
        if (bars_[i].active || (scroll_px_ - bars_[i].end_px) < kWaterfallMaxPx) {
            bars_[write_idx++] = bars_[i];
        }
    }
    bars_.resize(write_idx);

    if (cur_tile > last_tile_idx_) {
        if (!plan_.empty()) {
            struct PendingVis {
                int key_idx;
                double sub_t;
                double sub_px;
                double hold_sec;
            };
            std::vector<PendingVis> vis;
            uint64_t real_hits = 0;

            const size_t hi_end = std::min(cur_tile, plan_.size() - 1);
            for (size_t ti = last_tile_idx_ + 1; ti <= hi_end; ++ti) {
                const PlannedHit& ph = plan_[ti];
                if (ph.key_idx == 0xFF || ph.key_idx >= active_keys_) {
                    continue;
                }
                counts_[ph.key_idx]++;
                ++real_hits;

                double off_s = std::clamp(static_cast<double>(t_ns - chart.tiles[ti].t_ns) / 1e9, 0.0, clamped_dt);
                double sub_t = t_sec - off_s;
                double sub_px = scroll_px_ - off_s * scroll_speed_;
                double hold_s = static_cast<double>(ph.hold_ms) / 1000.0;
                vis.push_back({static_cast<int>(ph.key_idx), sub_t, sub_px, hold_s});
            }

            if (real_hits > 0) {
                total_hits_ += real_hits;
                last_hit_sec_ = t_sec;
                kps_window_.push_back({t_sec, real_hits});

                const size_t vis_limit = (vis.size() <= 16) ? vis.size() : 12;
                const size_t vis_start = vis.size() - vis_limit;
                for (size_t vi = vis_start; vi < vis.size(); ++vi) {
                    const auto& pv = vis[vi];
                    for (int k = 0; k < active_keys_; ++k) {
                        if (pressed_[k] && pv.sub_t >= release_sec_[k]) {
                            pressed_[k] = false;
                        }
                    }
                    trigger_visual_press(pv.key_idx, pv.sub_t, pv.sub_px, pv.hold_sec);
                }
            }
        } else {
            // Online fallback for oversized charts (> 2M tiles)
            uint64_t delta = static_cast<uint64_t>(cur_tile - last_tile_idx_);
            total_hits_ += delta;
            last_hit_sec_ = t_sec;

            double local_kps = (clamped_dt > 1e-5) ? (static_cast<double>(delta) / clamped_dt) : 10.0;
            if (cur_tile < chart.tiles.size() && chart.tiles[cur_tile].dt_ns > 0) {
                double tile_kps = 1e9 / static_cast<double>(chart.tiles[cur_tile].dt_ns);
                local_kps = std::max(local_kps, tile_kps);
            }

            double hold_sec = std::clamp(0.048 - local_kps * 0.00025, 0.028, 0.048);
            if (cur_tile < chart.tiles.size() && chart.tiles[cur_tile].hold_length >= 0 && cur_tile + 1 < chart.tiles.size()) {
                const double hdur = static_cast<double>(chart.tiles[cur_tile + 1].t_ns - chart.tiles[cur_tile].t_ns) / 1e9;
                if (hdur > hold_sec) hold_sec = hdur;
            }

            if (delta <= 16) {
                double frame_px = scroll_speed_ * clamped_dt;
                for (uint64_t step = 0; step < delta; ++step) {
                    double frac = static_cast<double>(delta - 1 - step) / static_cast<double>(delta);
                    double sub_t = t_sec - frac * clamped_dt;
                    double sub_px = scroll_px_ - frac * frame_px;
                    for (int k = 0; k < active_keys_; ++k) {
                        if (pressed_[k] && sub_t >= release_sec_[k]) {
                            pressed_[k] = false;
                        }
                    }
                    int key = pick_next_key(sub_t);
                    counts_[key]++;
                    trigger_visual_press(key, sub_t, sub_px, hold_sec);
                }
            } else {
                uint64_t per = delta / static_cast<uint64_t>(active_keys_);
                uint64_t rem = delta % static_cast<uint64_t>(active_keys_);
                for (int k = 0; k < active_keys_; ++k) {
                    counts_[k] += per;
                }
                for (uint64_t r = 0; r < rem; ++r) {
                    counts_[pick_next_key(t_sec)]++;
                }
                int vis_hits = (active_keys_ >= 36) ? 6 : 3;
                for (int v = 0; v < vis_hits; ++v) {
                    double off_s = (vis_hits - 1 - v) * 0.0025;
                    double sub_t = t_sec - off_s;
                    int key = pick_next_key(sub_t);
                    trigger_visual_press(key, sub_t, scroll_px_ - off_s * scroll_speed_, hold_sec);
                }
            }
            kps_window_.push_back({t_sec, delta});
        }

        if (cur_tile > 0 && cur_tile < chart.playable() && !chart.tiles[cur_tile].is_midspin) {
            double raw_ms = static_cast<double>(t_ns - chart.tiles[cur_tile].t_ns) / 1e6;
            double err_ms = std::clamp(raw_ms - 0.5 * clamped_dt * 1000.0, -100.0, 100.0);
            last_err_ms_ = err_ms;
            error_ticks_.push_back({err_ms, t_sec});
            while (error_ticks_.size() > 128) {
                error_ticks_.pop_front();
            }
        }

        last_tile_idx_ = cur_tile;
    }

    while (!error_ticks_.empty() && (t_sec - error_ticks_.front().time_sec) > 4.0) {
        error_ticks_.pop_front();
    }
    if (!error_ticks_.empty()) {
        double sum_abs = 0.0;
        for (const auto& et : error_ticks_) sum_abs += std::abs(et.err_ms);
        avg_abs_err_ms_ = sum_abs / static_cast<double>(error_ticks_.size());
    } else {
        avg_abs_err_ms_ = 0.0;
    }

    while (!kps_window_.empty() && (t_sec - kps_window_.front().first) > 1.0) {
        kps_window_.pop_front();
    }
    uint64_t win_hits = 0;
    for (const auto& entry : kps_window_) {
        win_hits += entry.second;
    }
    kps_ = static_cast<double>(win_hits);
}

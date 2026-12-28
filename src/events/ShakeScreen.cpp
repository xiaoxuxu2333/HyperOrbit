// ShakeScreen（屏幕抖动）—— SRC: ffxShakeScreenPlus.cs
//
//   ev_shake_screen   时间轴版本：正弦/余弦双轴、频率由 intensity 推、强度按 strength/100*0.45；
//   os_shake          SetConditionalEvents 的 TFX_SHAKE 一次性版本。
//   幅度包络按 ffxShakeScreenPlus.cs:26-58 精确复刻（ease 家族 multiplier × fadeOut 线性淡出）；
//   波形仍是确定性 sin 近似（原版是 DOTween.Shake 的随机航点，逐帧不可复现，C 类），
//   幅度系数 0.45 是按峰值/有效值校准的拟合值，不是源码常量（6.655 记录）。
#include "events.h"
#include "parse_temps.h"

#include "ev_common.h"

#include <algorithm>
#include <climits>
#include <cmath>

namespace ho::events {

namespace {

// SRC: ffxShakeScreenPlus.cs:26-58 —— 幅度包络是两段相乘：
//   ① multiplier：由 ease 家族定形状（Linear 恒 1；InOut* 走 DOTween 0→2 的三角 0→1→0；
//      Out* 是 1→0；其它 In* 是 0→1）
//   ② DOTween.Shake(..., fadeOut) 自带的线性淡出 (1-u)
// 旧写法把两段混成 `fade_out ? (1-ease) : 1`：fadeOut=false 时整套 ease 被丢掉，
//   In*/InOut* 也被当成 Out*。6.655 按上面两段重写（波形本身仍是确定性近似，属 C 类）。
enum class EaseFam : uint8_t { Linear = 0, In, Out, InOut };

inline EaseFam ease_family(EaseType e) {
    const int v = static_cast<int>(e);
    if (v <= 0 || e == EaseType::Unset) return EaseFam::Linear;
    switch ((v - 1) % 3) {   // easing.h 的枚举按 In/Out/InOut 三连排
        case 1: return EaseFam::Out;
        case 2: return EaseFam::InOut;
        default: return EaseFam::In;
    }
}

inline double shake_multiplier(EaseFam fam, EaseType e, double u) {
    switch (fam) {
        case EaseFam::Linear: return 1.0;
        case EaseFam::InOut: {
            const double v = 2.0 * eval_ease(e, u);   // DOTween.To(() => 0f, x => …, 2f).SetEase(ease)
            return v > 1.0 ? 2.0 - v : v;
        }
        case EaseFam::Out: return 1.0 - eval_ease(e, u);
        case EaseFam::In:
        default: return eval_ease(e, u);
    }
}

inline double shake_env(EaseType e, double u, bool fade_out) {
    const double m = shake_multiplier(ease_family(e), e, u);
    return fade_out ? m * (1.0 - u) : m;
}

}  // namespace

void ev_shake_screen(EvCtx& c) {
    const Chart& chart = c.chart;
    VfxState& out = c.out;
    out.shake_dx = 0.0;
    out.shake_dy = 0.0;
    out.shake_last_t0_ns = LLONG_MIN;
    // SRC: ffxShakeScreenPlus.cs:20-24 —— duration==0 直接跳过（不杀旧抖动）；新抖动 Kill(complete:true) 取代旧抖动
    int last_idx = -1;
    for (size_t si = 0; si < chart.shake_events.size(); ++si) {
        const auto& sh = chart.shake_events[si];
        if (sh.t_ns > c.t_ns) break;
        if (sh.manual_only) continue;
        if (sh.duration_ns > 0) last_idx = static_cast<int>(si);
    }
    if (last_idx < 0) return;
    const auto& sh = chart.shake_events[static_cast<size_t>(last_idx)];
    out.shake_last_t0_ns = sh.t_ns;
    if (c.t_ns > sh.t_ns + sh.duration_ns) return;
    const int vib = std::max(0, static_cast<int>(std::llround(20.0 * (static_cast<double>(sh.intensity) / 100.0))));
    if (vib == 0) return;
    const double el = static_cast<double>(c.t_ns - sh.t_ns) / 1e9;
    const double u = std::clamp(static_cast<double>(c.t_ns - sh.t_ns) / static_cast<double>(sh.duration_ns), 0.0, 1.0);
    const double env = shake_env(sh.ease, u, sh.fade_out != 0);
    const double ts_inv = 1.5 / std::max(0.01, static_cast<double>(chart.settings.tile_size));
    const double amp = (static_cast<double>(sh.strength) / 100.0) * 0.45 * ts_inv * env;
    const double freq = static_cast<double>(vib);
    out.shake_dx = std::sin(el * freq * 6.2831853 + 0.7) * amp;
    out.shake_dy = std::cos(el * freq * 5.7182818 + 1.9) * amp;
}

void os_shake(const VfxState::OneShot& o, float prog, int64_t t_ns, const Chart& chart, VfxState& out) {
    (void)prog;
    if (o.t1 > o.t0 && t_ns <= o.t1 && o.t0 >= out.shake_last_t0_ns) {
        out.shake_last_t0_ns = o.t0;
        const int vib = std::max(0, static_cast<int>(std::llround(20.0 * (static_cast<double>(o.f[1]) / 100.0))));
        if (vib == 0) {
            out.shake_dx = 0.0;
            out.shake_dy = 0.0;
            return;
        }
        const double el = static_cast<double>(t_ns - o.t0) / 1e9;
        const double raw_u = std::clamp(static_cast<double>(t_ns - o.t0) / static_cast<double>(o.t1 - o.t0), 0.0, 1.0);
        const double env = shake_env(o.ease, raw_u, o.i[0] != 0);
        const double ts_inv = 1.5 / std::max(0.01, static_cast<double>(chart.settings.tile_size));
        const double amp = (static_cast<double>(o.f[0]) / 100.0) * 0.45 * ts_inv * env;
        const double freq = static_cast<double>(vib);
        out.shake_dx = std::sin(el * freq * 6.2831853 + 0.7) * amp;
        out.shake_dy = std::cos(el * freq * 5.7182818 + 1.9) * amp;
    }
}

void store_shake_screen(ParseTemps& T) {
    auto& raw_shakes = T.raw_shakes;
    auto& floor = T.floor;
    auto& dur_val = T.dur_val;
    auto& ao_val = T.ao_val;
    auto& cam_ease = T.cam_ease;
    auto& sh_fade = T.sh_fade;
    auto& sh_str = T.sh_str;
    auto& ev_int = T.ev_int;
    auto& ev_tag = T.ev_tag;
                        raw_shakes.push_back({floor, dur_val, ao_val, sh_str, ev_int, sh_fade, cam_ease == EaseType::Unset ? EaseType::Linear : cam_ease, ev_tag});

}

}  // namespace ho::events

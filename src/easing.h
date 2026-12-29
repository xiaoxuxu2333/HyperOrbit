// easing.h — 缓动曲线（OutExpo/OutQuad…）+ 名字解析，全工程唯一实现。
#pragma once

#include <cmath>
#include <cstdint>
#include <string_view>

enum class EaseType : uint8_t {
    Linear = 0,
    InSine, OutSine, InOutSine,
    InQuad, OutQuad, InOutQuad,
    InCubic, OutCubic, InOutCubic,
    InQuart, OutQuart, InOutQuart,
    InQuint, OutQuint, InOutQuint,
    InExpo, OutExpo, InOutExpo,
    InCirc, OutCirc, InOutCirc,
    InBack, OutBack, InOutBack,
    InElastic, OutElastic, InOutElastic,
    InBounce, OutBounce, InOutBounce,
    // DOTween Flash 族。默认 SetEase(ease) 时 DOTween.defaultEaseOvershootOrAmplitude=1.70158
    // 被 (int) 截断成 1、period=0，等价于 Linear / InQuad / OutQuad / InOutQuad；
    // 完整 Flash 公式见 DG.Tweening.Core.Easing.Flash.cs（保留枚举名供解析）。
    Flash, InFlash, OutFlash, InOutFlash,
    Unset = 255
};

inline EaseType parse_ease(std::string_view s) noexcept {
    if (s.empty()) return EaseType::Linear;
    switch (s[0]) {
    case 'L':
        if (s == "Linear") return EaseType::Linear;
        break;
    case 'I':
        if (s.size() >= 3 && s[1] == 'n') {
            if (s.size() >= 5 && s[2] == 'O' && s[3] == 'u' && s[4] == 't') {
                std::string_view tail = s.substr(5);
                if (tail == "Sine") return EaseType::InOutSine;
                if (tail == "Quad") return EaseType::InOutQuad;
                if (tail == "Cubic") return EaseType::InOutCubic;
                if (tail == "Quart") return EaseType::InOutQuart;
                if (tail == "Quint") return EaseType::InOutQuint;
                if (tail == "Expo") return EaseType::InOutExpo;
                if (tail == "Circ") return EaseType::InOutCirc;
                if (tail == "Back") return EaseType::InOutBack;
                if (tail == "Elastic") return EaseType::InOutElastic;
                if (tail == "Bounce") return EaseType::InOutBounce;
                if (tail == "Flash") return EaseType::InOutFlash;
            } else {
                std::string_view tail = s.substr(2);
                if (tail == "Sine") return EaseType::InSine;
                if (tail == "Quad") return EaseType::InQuad;
                if (tail == "Cubic") return EaseType::InCubic;
                if (tail == "Quart") return EaseType::InQuart;
                if (tail == "Quint") return EaseType::InQuint;
                if (tail == "Expo") return EaseType::InExpo;
                if (tail == "Circ") return EaseType::InCirc;
                if (tail == "Back") return EaseType::InBack;
                if (tail == "Elastic") return EaseType::InElastic;
                if (tail == "Bounce") return EaseType::InBounce;
                if (tail == "Flash") return EaseType::InFlash;
            }
        }
        break;
    case 'O':
        if (s.size() > 3 && s[1] == 'u' && s[2] == 't') {
            std::string_view tail = s.substr(3);
            if (tail == "Sine") return EaseType::OutSine;
            if (tail == "Quad") return EaseType::OutQuad;
            if (tail == "Cubic") return EaseType::OutCubic;
            if (tail == "Quart") return EaseType::OutQuart;
            if (tail == "Quint") return EaseType::OutQuint;
            if (tail == "Expo") return EaseType::OutExpo;
            if (tail == "Circ") return EaseType::OutCirc;
            if (tail == "Back") return EaseType::OutBack;
            if (tail == "Elastic") return EaseType::OutElastic;
            if (tail == "Bounce") return EaseType::OutBounce;
            if (tail == "Flash") return EaseType::OutFlash;
        }
        break;
    case 'F':
        if (s == "Flash") return EaseType::Flash;
        break;
    default:
        break;
    }
    return EaseType::Linear;
}

namespace detail {
inline double out_bounce(double x) noexcept {
    constexpr double n1 = 7.5625;
    constexpr double d1 = 2.75;
    if (x < 1.0 / d1) {
        return n1 * x * x;
    } else if (x < 2.0 / d1) {
        x -= 1.5 / d1;
        return n1 * x * x + 0.75;
    } else if (x < 2.5 / d1) {
        x -= 2.25 / d1;
        return n1 * x * x + 0.9375;
    } else {
        x -= 2.625 / d1;
        return n1 * x * x + 0.984375;
    }
}
} // namespace detail

inline double eval_ease(EaseType e, double t) noexcept {
    if (t <= 0.0) return 0.0;
    if (t >= 1.0) return 1.0;
    constexpr double PI = 3.14159265358979323846;
    constexpr double c1 = 1.70158;
    constexpr double c2 = c1 * 1.525;
    constexpr double c3 = c1 + 1.0;
    // DOTween elastic exact parameters (EaseManager IL)
    constexpr double kElasticA = 1.70158;
    constexpr double kElasticPhi = 0.6283185307;      // asin(1/1.70158)
    constexpr double kElasticW = (2.0 * PI) / 0.3;    // 20.94395
    constexpr double kElasticWio = (2.0 * PI) / 0.45; // 13.96263

    switch (e) {
    case EaseType::Linear:
    case EaseType::Unset:
    case EaseType::Flash:
        return t;
    case EaseType::InSine:
        return 1.0 - std::cos((t * PI) * 0.5);
    case EaseType::OutSine:
        return std::sin((t * PI) * 0.5);
    case EaseType::InOutSine:
        return -(std::cos(PI * t) - 1.0) * 0.5;
    case EaseType::InQuad:
    case EaseType::InFlash:
        return t * t;
    case EaseType::OutQuad:
    case EaseType::OutFlash: {
        double u = 1.0 - t;
        return 1.0 - u * u;
    }
    case EaseType::InOutQuad:
    case EaseType::InOutFlash: {
        if (t < 0.5) return 2.0 * t * t;
        double u = -2.0 * t + 2.0;
        return 1.0 - (u * u) * 0.5;
    }
    case EaseType::InCubic:
        return t * t * t;
    case EaseType::OutCubic: {
        double u = 1.0 - t;
        return 1.0 - u * u * u;
    }
    case EaseType::InOutCubic: {
        if (t < 0.5) return 4.0 * t * t * t;
        double u = -2.0 * t + 2.0;
        return 1.0 - (u * u * u) * 0.5;
    }
    case EaseType::InQuart: {
        double t2 = t * t;
        return t2 * t2;
    }
    case EaseType::OutQuart: {
        double u = 1.0 - t;
        double u2 = u * u;
        return 1.0 - u2 * u2;
    }
    case EaseType::InOutQuart: {
        if (t < 0.5) {
            double t2 = t * t;
            return 8.0 * t2 * t2;
        }
        double u = -2.0 * t + 2.0;
        double u2 = u * u;
        return 1.0 - (u2 * u2) * 0.5;
    }
    case EaseType::InQuint: {
        double t2 = t * t;
        return t2 * t2 * t;
    }
    case EaseType::OutQuint: {
        double u = 1.0 - t;
        double u2 = u * u;
        return 1.0 - u2 * u2 * u;
    }
    case EaseType::InOutQuint: {
        if (t < 0.5) {
            double t2 = t * t;
            return 16.0 * t2 * t2 * t;
        }
        double u = -2.0 * t + 2.0;
        double u2 = u * u;
        return 1.0 - (u2 * u2 * u) * 0.5;
    }
    case EaseType::InExpo:
        return std::exp2(10.0 * t - 10.0);
    case EaseType::OutExpo:
        return 1.0 - std::exp2(-10.0 * t);
    case EaseType::InOutExpo:
        return t < 0.5
            ? std::exp2(20.0 * t - 10.0) * 0.5
            : (2.0 - std::exp2(-20.0 * t + 10.0)) * 0.5;
    case EaseType::InCirc:
        return 1.0 - std::sqrt(1.0 - t * t);
    case EaseType::OutCirc: {
        double u = t - 1.0;
        return std::sqrt(1.0 - u * u);
    }
    case EaseType::InOutCirc:
        if (t < 0.5) {
            double u = 2.0 * t;
            return (1.0 - std::sqrt(1.0 - u * u)) * 0.5;
        } else {
            double u = -2.0 * t + 2.0;
            return (std::sqrt(1.0 - u * u) + 1.0) * 0.5;
        }
    case EaseType::InBack:
        return c3 * t * t * t - c1 * t * t;
    case EaseType::OutBack: {
        double u = t - 1.0;
        return 1.0 + c3 * u * u * u + c1 * u * u;
    }
    case EaseType::InOutBack: {
        if (t < 0.5) {
            double u = 2.0 * t;
            return (u * u * ((c2 + 1.0) * u - c2)) * 0.5;
        }
        double u = 2.0 * t - 2.0;
        return (u * u * ((c2 + 1.0) * u + c2) + 2.0) * 0.5;
    }
    case EaseType::InElastic:
        return -kElasticA * std::exp2(10.0 * t - 10.0) * std::sin(t * kElasticW - kElasticPhi);
    case EaseType::OutElastic:
        return kElasticA * std::exp2(-10.0 * t) * std::sin(t * kElasticW - kElasticPhi) + 1.0;
    case EaseType::InOutElastic: {
        double w = 2.0 * t - 1.0;
        return t < 0.5
            ? -0.5 * kElasticA * std::exp2(10.0 * w) * std::sin(w * kElasticWio - kElasticPhi)
            : kElasticA * std::exp2(-10.0 * w) * std::sin(w * kElasticWio - kElasticPhi) * 0.5 + 1.0;
    }
    case EaseType::InBounce:
        return 1.0 - detail::out_bounce(1.0 - t);
    case EaseType::OutBounce:
        return detail::out_bounce(t);
    case EaseType::InOutBounce:
        return t < 0.5
            ? (1.0 - detail::out_bounce(1.0 - 2.0 * t)) * 0.5
            : (1.0 + detail::out_bounce(2.0 * t - 1.0)) * 0.5;
    }
    return t;
}

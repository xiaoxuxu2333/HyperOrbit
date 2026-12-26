#pragma once
// systems/planet/planet.h — 行星系统（6.561 从 renderer.h / renderer_parts\core.inl 外提）
//
// 原版 scrPlanet.cs：行星角 = 上一块砖的交出角 + 旋向 x 扫过角度 x 缓动后的时间比；
// 圆心是当前砖心（蓝球位置），红球绕它转。AutoPlayState 是逐帧求值产物，
// 渲染（render_world / render_tiles）、相机、判定都只读它，没有人反写。
#include <cmath>
#include <cstdint>

#include "systems/track/chart.h"

// 角度归一到 [0, 360)。渲染侧到处要用，唯一实现在这里（原 renderer_shared.h:25）。
inline double wrap360(double a) {
    a = std::fmod(a, 360.0);
    return a < 0.0 ? a + 360.0 : a;
}

struct AutoPlayState {
    size_t cur_tile = 0;
    double pivot_x = 0.0;
    double pivot_y = 0.0;
    // 行星绕转的圆心 = 当前砖心（蓝球所在位置），红球绕它转。
    double orbit_cx = 0.0;
    double orbit_cy = 0.0;
    double orbit_deg = 0.0;
    double hold_off_x = 0.0;
    double hold_off_y = 0.0;
    double bpm = 100.0;
    uint8_t planets = 2;
    uint8_t pivot_parity = 0;
    float orbit_radius = 1.0f;
    // 第三颗行星（原版 scrPlanet.cs:529-550；endingTween 常态为 0，只有末砖补到 1）：
    //   n3 = 2 + planet3_t（2↔3 过渡按时间比例线性）、R12 = R/(2 sin(π/n3))、
    //   a4 = orbit_deg − 90(n3−2)/n3、a13 = a4 − 360(2/n3 + 0.5)、p3 = orbit_c + R12(vec a4 + vec a13)。
    //   收敛态 n3=3 化简成 R@(orbit_deg−60°) ⇒ 三球是**边长一砖的正三角形**，被选球在砖心；
    //   既不是对径 180°，也不是 120° 均分（6.638 更正 6.637 的 120° 均分写法）。
    float p3_x = 0.0f;
    float p3_y = 0.0f;
    float planet3_t = 0.0f;
    bool p3_visible = false;
};

// Evaluated per frame in O(log N)
AutoPlayState eval_autoplay(const Chart& chart, int64_t t_ns);

    if (waves >= 0.0) {
        // 6.386：_TimeX 走真值口径（vfx.cpp waves_time = 首个 Waves 启用时刻起的启用时长，
        //   不含 +1；原版 t=13 ⇒ 5.006、t=17 ⇒ 8.003，见 docs 台账 6.353/6.386）
        float tx = waves_time;
        float vy = 1.0 - uv.y;
        uv.x += 0.009 * sin(waves * (0.07 * tx + vy))
              + 0.005 * sin((waves - 10.0) * (0.10 * tx + vy));
    }
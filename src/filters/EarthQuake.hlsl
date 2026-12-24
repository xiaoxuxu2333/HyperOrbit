    if (eq_x != 0.0 || eq_y != 0.0) {
        float eqSeed = trunc(time_sec * eq_speed);
        // 6.530 勘误：asm L30/L33 是 `dp2 r0.xx|yy, l(12.989800, 78.233002)` —— 种子标量铺满双通道
        //   与两个权重做点积（= seed*(12.9898+78.233)），此前只乘了 12.9898，抖动图案与原版不是同一张图。
        float eqHx = frac(sin(dot(float2(eqSeed, eqSeed), float2(12.9898, 78.233))) * 43758.546875);
        float eqHy = frac(sin(dot(float2(eqSeed + 23.0, eqSeed + 23.0), float2(12.9898, 78.233))) * 43758.546875);
        float2 eqOff = float2(eq_x * (eqHx - 0.5), -eq_y * (eqHy - 0.5));
        uv = frac(uv + eqOff);   // Unity 默认 sampler Repeat ⇒ wrap
    }
    if (fxscan_on > 0.5) {
        float T = fxscan_time, Sz = fxscan_size, Sp = fxscan_speed;
        float3 c0 = SceneColAt(i.uv);
        float ph = Sp * T;
        float x = (i.uv.x - 0.4) - frac(sin(ph) * 0.666667);
        float lo = x * 4.0 - Sz;
        float hi = x * 4.0 + Sz;
        if (c0.r >= lo) {
            if (c0.r < hi) {
                float2 uv2 = float2(i.uv.x + sin(ph * 9.0), i.uv.y - 5.0 * T);
                col = SceneColAt(uv2) + float3(1.0, -1.0, -1.0);
            }
        }
    }
    if (dfg_on > 0.5) {
        float T = dfg_time;
        float uu = i.uv.x, vv = 1.0 - i.uv.y;
        float c4 = sin((vv + T) * 4.0), c8 = sin((vv + T) * 8.0), c40 = sin((vv + T) * 40.0);
        float c5 = sin((vv + T) * 5.0);
        float cu10 = sin((uu + T) * 10.0), cu30 = sin((uu + T) * 30.0);
        float dy = cu10 * 0.01 + c5 * 0.05 + cu30 * 0.004;
        float yy = dfg_dist * dy + vv;
        float dx = c4 * 0.0266 + c8 * 0.003 + c40 * 0.0025;
        float xx = dfg_dist * dx + uu;
        col = SceneColAt(clamp(float2((xx + 0.11) * 0.79, 1.0 - (yy + 0.11) * 0.79), 0.0, 1.0));
    }
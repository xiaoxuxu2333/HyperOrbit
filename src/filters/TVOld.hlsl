    if (tvold_on > 0.5) {
        float T = tvold_time;
        float u2 = i.uv.x, v2 = 1.0 - i.uv.y;
        float r1x = floor((u2 / v2) * u2 * 200.0);
        float r1y = floor(v2 * 200.0);
        float sz = min(sin(T * 5.6 + v2 * 6.0) + 1.25, 1.0);
        float hh = min(frac(sin((r1x * T * 0.001) * 12.9898 + (r1y * T * 0.001) * 78.233) * 43758.546875) + 0.5, 1.0);
        float gg = sz * 0.75 + (hh - 0.75);
        float3 s = SceneColAt(i.uv);
        float2 q2 = i.uv - 0.5;
        float dd = sqrt(dot(q2, q2));
        float vg = 1.0 - 2.8 * exp2(log2(max(dd, 1e-9)) * 2.1);
        col = vg * float3(gg * s.r, gg * s.r, gg * s.r + 0.052);
    }
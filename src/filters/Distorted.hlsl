    if (tvd_on > 0.5) {
        float tT = tvd_time;
        float ty = 1.0 - i.uv.y;
        float t1 = frac(sin(dot(float2(tT, ty * 25.0), float2(12.9898, 78.233))) * 43758.546875);
        float tz = frac(sin(dot(float2(15.0 * tT, ty * 80.0), float2(12.9898, 78.233))) * 43758.546875);
        float c1 = sin(80.0 * ty * tT * 0.0285714);
        float c2 = sin(25.0 * ty * tT * 0.0285714);
        float td = tvd_dist * (0.004 * t1 * c2 + 0.003 * tz * c1);
        float txx = i.uv.x + td;
        float sy = i.uv.y;
        float3 ca = SceneColAt(clamp(float2(txx + tvd_rgb, sy), 0.0, 1.0));
        float3 cb = SceneColAt(clamp(float2(txx, sy), 0.0, 1.0));
        float3 cc = SceneColAt(clamp(float2(txx - tvd_rgb, sy), 0.0, 1.0));
        col = float3(cc.r, cb.g, ca.b) - 0.04 * sin(ty * 800.0);
    }
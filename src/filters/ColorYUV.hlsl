    if (yuv_on > 0.5) {
        float3 s = col;
        float uu = -0.147 * s.r - 0.289 * s.g + 0.436 * s.b + yuv_u;
        float yy = dot(s, float3(0.299, 0.587, 0.114)) + yuv_y;
        float vv = 0.615 * s.r - 0.515 * s.g - 0.100 * s.b + yuv_v;
        float g1 = -uu * 0.395 + yy;      // r1.z（中间量）
        col = float3(vv * 1.140 + yy, -vv * 0.581 + g1, uu * 2.032 + yy);
    }
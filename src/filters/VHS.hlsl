    if (tvh_on > 0.5) {
        const float2 K2 = float2(11.9898, 75.133);
        float T = tvh_time;
        float v = 1.0 - i.uv.y, u2 = i.uv.x;
        float rz = frac(sin(dot(float2(v, T + 2.0), K2)) * 43528.148438);
        float ry = frac(sin(dot(float2(v, T + 1.0), K2)) * 43528.148438);
        float rx = frac(sin(dot(float2(v, T), K2)) * 43528.148438);
        float h2 = frac(sin(dot(float2(T, v), K2)) * 43528.148438);
        float jx = (h2 - 0.5) / tvh_cryp;
        float b = frac(T * tvh_cali + v) + (frac(sin(T * 87.1228) * 43528.148438) - 0.5) / tvh_para;
        float2 uv1 = float2(u2 + jx, 1.0 - b);
        float3 c0 = SceneColAt(uv1);
        float3 nz = float3(rx, ry, rz) - 0.5;
        float3 cbase = c0 + nz * 0.1;
        float3 cwhite = cbase + tvh_white;
        float hb = frac(sin(dot(float2(floor(b * 80.0) + T, floor(uv1.x * 50.0)), K2)) * 43528.148438);
        float z1 = 11.5 - 30.0 * uv1.y;
        float z2 = 1.5 - 5.0 * uv1.y;
        bool cond = (z1 < hb) || (hb < z2);
        col = cond ? cbase : cwhite;
    }
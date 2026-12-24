    if (comp_on > 0.5 && comp_par > 0.0) {
        float t12 = round(comp_time * 12.0);   // asm L30-31: round_ni(_TimeX*12)
        float4 fq = floor(uv.xyxy * float4(24.0, 19.0, 38.0, 14.0)) * (4.0 * t12);
        float seed = frac(sin(dot(float2(t12 * 2.0, t12), float2(127.1, 311.7))) * 43758.546875);
        float ga = dot(fq.xy, float2(127.1, 311.7));
        float gb = dot(fq.zw, float2(127.1, 311.7));
        float g1 = frac(sin(ga) * 43758.546875);
        float g2 = frac(sin(gb) * 43758.546875);
        float g1c = g1 * g1 * g1;
        float g2c = g2 * g2 * g2;
        uv.x += seed * g1c * comp_par * g2c * 0.02;
    }
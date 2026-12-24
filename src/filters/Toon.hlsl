    if (toon_on > 0.5) {
        // ⚠ 两条回改（2026-12-18，orbitprobe 取到 Threshold/DotSize 真值后重解 asm）：
        //   1) DXBC round_ni = floor（不是就近取整）；round_pi = ceil。
        //   2) 原版 uv 是底原点，我们 i.uv 是顶原点 ⇒ 所有 dv 取反。
        //   q(x) = ( floor(5*pow(2.5*x*rsqrt(dot(c,c)+1), 0.65)) * 0.2 )^(1/0.65)，三个通道各自算
        float d = toon_dot * 0.001953;
        float3 c0 = SceneColAt(i.uv);
        float3 c2 = SceneColAt(float2(i.uv.x, i.uv.y - d));          // (u, v+d)
        float3 c3 = SceneColAt(float2(i.uv.x + d, i.uv.y - d));      // (u+d, v+d)
        float3 c4 = SceneColAt(float2(i.uv.x - d, i.uv.y - d));      // (u-d, v+d)
        float3 c5 = SceneColAt(float2(i.uv.x - d, i.uv.y + d));      // (u-d, v-d)
        float3 c6 = SceneColAt(float2(i.uv.x + d, i.uv.y + d));      // (u+d, v-d)
        const float4 LW = float4(0.1125, 0.22125, 0.04125, 0.25);
        float l2 = dot(float4(c2, 1.0), LW);
        float l3 = dot(float4(c3, 1.0), LW);
        float l4 = dot(float4(c4, 1.0), LW);
        float l5 = dot(float4(c5, 1.0), LW);
        float l6 = dot(float4(c6, 1.0), LW);
        float A2 = l3 + 2.0 * l2 + l4 - 3.0 * l5 - l6;
        float B2 = l3 + l6 - l5 - l4;
        float edge = ((A2 * A2 + B2 * B2) > 0.04) ? -1.0 : 0.0;   // asm: and r0.x,lt,0xbf800000 ⇒ -1
        float nrm = rsqrt(max(dot(float4(c0, 1.0), float4(c0, 1.0)), 1e-8));  // dp4 c,c 含 alpha=1
        float qr = pow(0.2 * floor(5.0 * pow(max(2.5 * c0.r * nrm, 1e-6), 0.65)), 1.538462);
        float qg = pow(0.2 * floor(5.0 * pow(max(2.5 * c0.g * nrm, 1e-6), 0.65)), 1.538462);
        float qb = pow(0.2 * floor(5.0 * pow(max(2.5 * c0.b * nrm, 1e-6), 0.65)), 1.538462);
        float3 ct = float3(qr, qg, qb) * toon_thr + edge;
        if (12.8 * (ct.z + ct.x) < ct.y) ct = 0.0;
        float lum = dot(ct, float3(0.2126, 0.7152, 0.0722));
        float Yv = 0.0, Zv = 0.0;
        if (lum > 0.25) { Yv = 0.5 * lum;  Zv = 0.75 * lum; }
        if (lum > 0.50) { Yv = 0.7 * lum;  Zv = 0.90 * lum; }
        if (lum > 0.75) { Yv = 0.5 * lum;  Zv = lum; }
        float ox = (lum > 0.95) ? lum : Yv;
        float oy = (lum > 0.95) ? lum : Zv;
        col = float3(ox, oy, lum);
    }
    if (fmod(ws_flags, 512.0) > 255.5) {   // ws_flags bit8（float 值 256）
        float3 ssrc = col.rgb;
        float2 p  = uv - 0.5;
        float2 q  = p * 2.0;
        // 组件 IL：TimeX 从 1.0 起，每帧 TimeX += deltaTime/4 ⇒ shader 收到的时间 = 1 + t/4
        float  t  = time_sec * 0.25 + 1.0;

        float  A  = round(t * 1.3);
        float  B  = frac(t * 3048.656006);
        float  h0 = frac(sin(A) * 43758.546875);
        float  h1 = frac(sin(A + 1.0) * 43758.546875);
        float  H  = lerp(h0, h1, B) * 0.8 + 0.4;     // r1.w：0.4..1.2

        float acc = 0.0;      // r2.x
        float wgt = 0.6;      // r2.y
        float scl = 1.0;      // r2.z

        for (int it = 0; it < 3; ++it) {
            float2 r3xy = q * scl;
            float2 r3zw = round(q * scl + 5.0);
            float2 fqq  = frac(r3xy);

            // 第一层 3×3 搜索（种子 = r3zw / fqq）
            float2 bst = float2(8.0, 8.0);   // (min, prevMin)
            for (int ox = -1; ox <= 1; ++ox) {
                float fy = float(ox);
                float2 b2 = float2(8.0, 8.0);      // 每列重置（asm 82 行 mov r4.zw, r5.yz）
                for (int oy = -1; oy <= 1; ++oy) {
                    float fx = float(oy);
                    float2 d = float2(fx, fy) - fqq;
                    float2 cell = r3zw + float2(fx, fy);
                    float s1 = sin(dot(cell, float2(591.320007, 154.076996)) + t);
                    float c1 = cos(dot(cell, float2(391.320007, 49.077000)) + t);
                    float2 pt = float2(frac(s1), frac(c1)) * 0.30 + d;   // 4.z = _Distortion
                    float cheb = max(abs(pt.x), abs(pt.y));
                    if (cheb < b2.x) { b2.y = b2.x; b2.x = cheb; }       // 记 (min, second-min)
                }
                bst = b2;
            }
            float e1 = bst.y - bst.x * 1.0;          // 85 行：second − min·(4.y=1)

            // 第二层（仅 it>0）：88 行把种子换成 q*scl*0.5 + t
            float e2 = 0.0;
            if (it > 0) {
                float2 s2 = r3xy * 0.5 + t;
                float2 r4xy = round(s2 + 50.0);
                float2 r3x2 = frac(s2);
                float2 bst2 = float2(8.0, 8.0);
                for (int ox2 = -1; ox2 <= 1; ++ox2) {
                    float fy2 = float(ox2);
                    float2 b2b = float2(8.0, 8.0);
                    for (int oy2 = -1; oy2 <= 1; ++oy2) {
                        float fx2 = float(oy2);
                        float2 d2 = float2(fx2, fy2) - r3x2;
                        float2 cell2 = r4xy + float2(fx2, fy2);
                        float s3 = sin(dot(cell2, float2(591.320007, 154.076996)) + t);
                        float c3 = cos(dot(cell2, float2(391.320007, 49.077000)) + t);
                        float2 pt2 = float2(frac(s3), frac(c3)) * 0.30 + d2;
                        float cheb2 = max(abs(pt2.x), abs(pt2.y));
                        if (cheb2 < b2b.x) { b2b.y = b2b.x; b2b.x = cheb2; }
                    }
                    bst2 = b2b;
                }
                e2 = bst2.y - bst2.x * 1.0;          // 125 行

                // 126-136：两层边距各过一次"近似 smoothstep"再相乘平方
                float d1 = saturate(e1 * 10.0);
                float sm1 = 1.0 - (3.0 - 2.0 * d1) * d1 * d1;
                float d2 = saturate(e2 * 12.5);
                float sm2 = 1.5 - (3.0 - 2.0 * d2) * d2 * d2;
                float v = (sm1 * sm2) * (sm1 * sm2);
                acc = wgt * v + acc;
            }

            // 138-156：用第一层边距生成 0.1..5.6 的种子 → sin-hash → 与 H 混合后累加
            float d0 = saturate(e1 * 3.333333);
            float sm0 = 1.0 - (3.0 - 2.0 * d0) * d0 * d0;
            float seed = sm0 * 5.5 + 0.1;
            float si   = round(seed);
            float sx   = frac(frac(seed * 2345.120117) * (frac(sin(si + 1.0) * 43758.546875)
                            - frac(sin(si) * 43758.546875)) + frac(sin(si) * 43758.546875));
            float add = wgt * sx;
            acc = (it > 0) ? (add + acc) : (add * H + acc);   // 156 行 movc

            wgt *= 0.7;       // 157 行
            scl *= 3.0;
        }

        // 160-169：中心高斯衰减 + 指数提升 + 4.x
        float rad = length(q);
        float g = exp(-0.865617 * rad);
        g = acc * g;
        g = g * 1.2;
        g = exp(log(max(g, 1e-6)) * 2.5);
        g = g * 10.0;                     // cb0[4].x = _Value = ShapeFormula = 10.0（最终强度倍乘）

        // 170-179：半径掩码（cb0[7].x=_BorderSize=1.0 → 过渡宽度 0.15；cb0[6].w=_Radius=0.77）
        //   注意语义：掩码=1（半径内）⇒ 保持原图；掩码=0（半径外）⇒ 叠加特效色，即"外圈光效"
        float bw = 1.0 * 0.15;
        float dm = saturate((length(-q) - 0.77) / bw);
        dm = 1.0 - (3.0 - 2.0 * dm) * dm * dm;

        // 180-186：cb0[5].xxyz = (_BorderColor.r, _BorderColor.r, _BorderColor.g) = (0,0,0.20)
        //   （asm 就是 xxyz 取法，照抄；_BorderColor 由组件 SetColor 为 (0,0.2,1)）
        float3 cadd = g * float3(0.0, 0.0, 0.20) + ssrc;
        float3 cmix = dm * (ssrc - cadd) + cadd;
        float a = 1.0 - sc_alpha;          // cb0[6].x = _AlphaHexa；未传=0 ⇒ a=1 原图直通
        col = a * (ssrc - cmix) + cmix;
    }
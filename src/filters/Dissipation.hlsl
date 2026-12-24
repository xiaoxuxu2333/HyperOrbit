    if (diss_on > 0.5) {
        float inten = max(uv.y + 6.0 * frac(diss_val * 0.333333) - uv.x - 1.0, 0.0);
        inten *= inten;
        if (inten > 1e-6) {
            float2 p = uv;
            float3 acc = 0.0;
            [loop] for (int i = 1; i < 10; ++i) {
                float2 ctr = p + 0.5;
                float2 dv = 0.0;
                [loop] for (int j = 0; j < 6; ++j) {
                    float e = exp((float)j);
                    float3 s = SrcCol4(e * ctr * 0.001).rgb;
                    dv += (s.xy - 0.5) / e;
                }
                p += inten * dv * 0.01 / (float)i;
                p.y -= inten * 0.003;
                acc += SrcCol4(p).rgb;
            }
            col = acc * 0.1;
        } else {
            // asm 外层 9 次采样累加后 ÷10（acc·0.1）；inten=0 时 p 不动，9 次同点采样
            // ⇒ 输出 0.9·输入（恒等区也衰减，不是短路原样）。2026-12-18 复验：原版纯色块
            // orig/mine≈0.898–0.900，坐实此衰减。
            col *= 0.9;
        }
    }
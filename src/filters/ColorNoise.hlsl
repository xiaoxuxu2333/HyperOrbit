    if (cnoise_on > 0.5) {
        // 相位：实测「i.uv（像素中心）」与「i.uv - 半像素」两版逐像素差 mean|d| 8.48 vs 8.50，
        //   均值一致而图案不可对齐 ⇒ 相位由原版 RT 采样网格决定，保留 i.uv（不改）。
        float cn = frac(sin(dot(i.uv, float2(12.9898, 78.233))) * 43758.546875);
        col = lerp(col, float3(cn, cn, cn), cnoise_val);
    }
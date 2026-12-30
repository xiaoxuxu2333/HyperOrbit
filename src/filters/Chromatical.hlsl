    if (ctv_on > 0.5) {
        float cr0 = ctv_speed * ctv_time;
        float cca = sin(6.0 * cr0);
        // asm: sincos r0.xy, null, ... —— dst0 = sin（dst1 = null），两项均为 sin
        float csa = sin(12.0 * cr0);
        float crr = (csa * 0.5 + 1.0) * ((cca + 1.0) * 0.5);
        float camp = 0.05 * (crr * crr * crr);
        float2 cdv = i.uv - 0.5;
        float cd = length(cdv);
        float coff = camp * (cd * ctv_fade) * ctv_inten;
        float3 cm = SceneColAt(i.uv);
        float3 csr = SceneColAt(clamp(float2(i.uv.x + coff, i.uv.y), 0.0, 1.0));
        float3 csl = SceneColAt(clamp(float2(i.uv.x - coff, i.uv.y), 0.0, 1.0));
        // asm: mad r0.xzw, -cos*0.04, r2.xxyz  —— 目标 mask xzw 取 swizzle 的分量 0/2/3，
        //   即 (sR.r-c, m.g-c, sL.b-c)：经典三分量错位（红取右、绿取中、蓝取左）
        float cc4 = 0.04 * sin((1.0 - i.uv.y) * 800.0);
        float cq  = 1.0 - cd * 0.5;
        float3 cb3 = float3(csr.r, cm.g, csl.b) - cc4;
        float3 cpre = cb3 * cq - cm;
        col = ctv_fade * cpre + cm;
    }
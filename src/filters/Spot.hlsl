    if (spot_on > 0.5) {
        // ⚠ center 是 Vector2 字段：谱面写不进去，ADOFAI 的 notFound 分支把它写成 (0,0)，
        //   不是 .ctor 的 (0.5,0.5)。Unity (0,0) = 左下角 ⇒ 我方（y 向下）为 (0,1)。
        float2 d = float2(0.0, 1.0) - i.uv;
        float dist = length(d);
        float x = saturate((dist - spot_r) * 6.666667);
        col *= (1.0 - x * x * (3.0 - 2.0 * x));
    }
    if (dlines_on > 0.5) {
        float2 uvp = i.uv;            // 取色用 i.uv（顶原点，采样位置正确）
        float m = max(max(SceneColAt(uvp).r, SceneColAt(uvp).g), SceneColAt(uvp).b);
        // fA 的相位用原版 Unity 的 uv（底原点）：v_flip = 1 - uv.y。
        // (u+v+500)*345.678 对 v 的 1.0 偏移极敏感（相位只差 0.678），不翻会整片错相。
        float vf = 1.0 - uvp.y;
        float fA = frac((dlines_p + 345.678009) * (uvp.x + vf + 500.0));
        float ms = m * dlines_s;
        float fB = frac(ms);
        float fl = floor(ms);   // round_ni
        float rpi = ceil(ms);   // round_pi
        float q = (fA < fB) ? rpi : fl;
        float g = q / dlines_s;
        col = float3(g, g, g);
    }
    if (comics_on > 0.5) {
        float3 c = SceneColAt(i.uv);
        float3 v = (c * 8.88 - 0.5) * 8.39 + 0.5;
        float m = (v.r > 0.9 && v.g < 0.4 && v.b < 0.4) ? 1.0 : 0.0;
        float x = saturate((c.r - comics_dot) * 10.0);
        float st = x * x * (3.0 - 2.0 * x);
        col = (m > 0.5) ? float3(1.0, 0.0, 0.0) : float3(st, st, st);
    }
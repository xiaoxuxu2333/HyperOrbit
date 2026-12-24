    if (bf_on > 0.5 && bf_size > 1e-6) {
        float2 p = (i.uv - 0.5) * (bf_size / max(bf_dis, 1e-6));
        float d = length(p);
        float f = (1.0 - d) * bf_size;
        p = (abs(f) > 1e-6) ? (p / f) : float2(1e6, 1e6);
        col = SceneColAt(p + 0.5);
    }
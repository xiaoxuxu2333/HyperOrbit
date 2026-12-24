    if (lens_on > 0.5) {
        float2 c = float2(0.5 + 0.5 * lens_cx, 0.5 + 0.5 * lens_cy);
        float2 p = i.uv - c;
        float len = length(p);
        p = (len > 1e-6) ? (p / len) : float2(0.0, 0.0);
        col = SceneColAt(i.uv - p * lens_dis * 0.1);
    }
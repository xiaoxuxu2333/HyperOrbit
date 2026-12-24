    if (flush_on > 0.5) {
        float f = flush_time * 0.1;
        f = f - trunc(f);
        float2 p = i.uv - 0.5;
        float d = length(p);
        float w = sqrt(1.414214 * (0.5 - d));
        float ph2 = (f * 10.0 + flush_value) * w * 3.0;
        float val = cos(ph2) * (p.x + p.y) * 0.0625;
        col = SceneColAt(float2(i.uv.x + val, i.uv.y - val));
    }
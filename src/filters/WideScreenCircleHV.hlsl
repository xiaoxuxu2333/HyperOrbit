    if (vig_on > 0.5) {
        float2 d = i.uv - 0.5;
        float sm = -vig_smooth;
        float s;
        if (vig_kind < 0.5) {
            float r = sqrt(dot(d, d));
            float t = saturate((r - vig_size) / sm);
            s = 1.0 - (3.0 - 2.0 * t) * t * t;
        } else {
            float ax = abs(d.x) * 1.41421356, ay = abs(d.y) * 1.41421356;
            float tx = saturate((ax - vig_size) / sm);
            float ty = saturate((ay - vig_size) / sm);
            float sx = 1.0 - (3.0 - 2.0 * tx) * tx * tx;
            float sy = 1.0 - (3.0 - 2.0 * ty) * ty * ty;
            s = sx + sy;
        }
        col = col * (1.0 - s);
    }
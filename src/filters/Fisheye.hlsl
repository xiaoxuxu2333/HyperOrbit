    if (abs(fisheye - 0.5) > 1e-6) {
        float2 d = uv - 0.5;
        float r = sqrt(dot(d, d));
        float t = fisheye - 0.5;
        float2 dir = d / max(r, 1e-6);
        if (abs(t) > 1e-6 && r >= 1e-6) {
            float ratio = 1.0;
            if (t > 0.0) {
                float k1 = 4.442894 * t;
                float num = tan(r * k1);
                float den = tan(k1 * 0.5);
                ratio = num / ((abs(den) < 1e-5) ? ((den < 0) ? -1e-5 : 1e-5) : den);
            } else {
                float k1 = -44.42894 * t;
                float k1b = -22.214468 * t;
                float num = atan(r * k1);
                float den = atan(k1b);
                ratio = num / ((abs(den) < 1e-5) ? ((den < 0) ? -1e-5 : 1e-5) : den);
            }
            uv = 0.5 + dir * 0.5 * ratio;
        }
    }
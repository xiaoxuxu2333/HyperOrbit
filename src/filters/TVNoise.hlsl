    if (tvq_on > 0.5) {
        float q = floor(tvq_time * 20.0);
        precise float px = floor(i.uv.x * 1280.0) * 0.000781;
        precise float py = floor(i.uv.y * 720.0) * 0.001389;
        precise float ax = q * px;
        precise float ay = q * py;
        float hn = frac(sin(dot(float2(ax, ay), float2(12.9898, 78.233))) * 43758.546875);
        col *= (1.0 - hn * tvq_fade);
    }
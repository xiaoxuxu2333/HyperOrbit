    if (dd_on > 0.5) {
        float dt0 = dd_time * 0.75;
        float2 uv_u = float2(i.uv.x, 1.0 - i.uv.y);
        float2 duv1 = (float2(sin(dt0), cos(dt0)) + uv_u) * dd_dist * 0.15;
        float dar = SceneColAt(float2(duv1.x, 1.0 - duv1.y)).r;
        float2 duv2 = float2(dar * dd_dist * 0.05 + i.uv.x, i.uv.y);
        col = SceneColAt(duv2);
    }
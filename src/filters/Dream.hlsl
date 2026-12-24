    if (dd_on > 0.5) {
        float dt0 = dd_time * 0.75;
        float2 duv1 = (float2(cos(dt0), sin(dt0)) + i.uv) * dd_dist * 0.15;
        float dar = SceneColAt(duv1).r;
        float2 duv2 = float2(dar * dd_dist * 0.05 + i.uv.x, i.uv.y);
        col = SceneColAt(duv2);
    }
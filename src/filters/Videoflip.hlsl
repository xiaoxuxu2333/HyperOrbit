    if (tvflip_on > 0.5) {
        float ph = tvflip_time - floor(tvflip_time);
        float ysrc = i.uv.y + 1.0 - ph;
        ysrc = ysrc - floor(ysrc);
        col = SceneColAt(float2(i.uv.x, ysrc));
    }
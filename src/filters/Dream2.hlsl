    if (dd2_on > 0.5 && (copy_mode < 0.5 || (copy_mode > 7.5 && copy_mode < 8.5))) {
        float T = dd2_time;
        float v = 1.0 - i.uv.y;
        float su = i.uv.x * dd2_speed + dd2_dist * T;
        float sv = v * dd2_speed + dd2_dist * T;
        float aa = 1.0 + 0.5 * sin(su);
        float bb = 1.0 + 0.5 * cos(sv);
        float rx = aa + sin(bb);
        float ry = cos(aa) + bb;
        float2 uv2 = float2((i.uv.x + 0.02 * rx) * 0.9, 1.0 - (v + 0.02 * ry) * 0.9);
        col = (copy_mode > 7.5) ? ChainColAt(uv2) : SceneColAt(uv2);
    }
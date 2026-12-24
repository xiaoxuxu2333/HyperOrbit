    if (fmod(ws_flags, 4.0) > 1.5 && IsFinalPass(copy_mode)) {
        float sm_v = floor(ws_v / 1000.0);
        float size_v = ws_v - sm_v * 1000.0 - 1.0;
        float Xv = (size_v > 0.0) ? (size_v * 0.01) : 0.0;
        float Yv = (sm_v > 0.0) ? (sm_v * 0.01) : 0.0004;
        float dv = 1.41421356 * abs(i.uv.x - 0.5);
        float tv = saturate((Xv - dv) / max(Yv, 1e-4));
        col *= tv * tv * (3.0 - 2.0 * tv);
    }
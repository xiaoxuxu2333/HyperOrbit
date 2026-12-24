    if (fxgrid_on > 0.5) {
        float S = fxgrid_s;
        float vb = 1.0 - i.uv.y;                  // 原版 uv 底原点
        float2 sv = float2(i.uv.x * 60.0, vb * 35.3);
        float2 iu = floor(sv);
        float2 fr = frac(sv);
        float lY = dot(SceneColAt(float2(i.uv.x, 1.0 - iu.y * 0.028329)), float3(0.33, 0.33, 0.33));
        float lX = dot(SceneColAt(float2(iu.x * 0.016667, 1.0 - vb)), float3(0.33, 0.33, 0.33));
        float k = 1.0 - 0.3 * S;
        float thr = 0.15 * S;
        float dY = fr.y - 0.15 * S - k * lY;
        float dX = fr.x - 0.15 * S - k * lX;
        float hit = (abs(dY) < thr || abs(dX) < thr) ? 1.0 : 0.0;
        float avg = 0.5 * (lX + lY);
        float gy = hit > 0.5 ? avg : 0.3 * avg;
        col = float3(0.0, gy, 0.0);
    }
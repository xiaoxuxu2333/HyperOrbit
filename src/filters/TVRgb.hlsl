    if (tvrgb_on > 0.5) {
        float cell = 6.0 * tvrgb_dist;
        float W = 1.0 / inv_w, H = 1.0 / inv_h;
        // 行相位校准：实测原版坏行落在 y ≡ 0 (mod 6)，我方 i.uv*H = y+0.5 会落到 y ≡ 5，
        //   常量偏 1 px（x 方向无需偏移，列相位本来就对齐）。见台账 6.416。
        float py = i.uv.y * H - 1.0;
        float px = i.uv.x * W;
        float ra = sign(py / cell) * frac(abs(py / cell)) * cell;
        float bb = px / cell;
        float rb = sign(bb) * frac(abs(bb)) * cell;
        // 采样点 = (round(b)*cell/W, round(a)*cell/H)，照 asm 直译（半像素混合细节见台账 6.416）
        float2 suv = float2(round(bb) * cell * inv_w, round(py / cell) * cell * inv_h);
        float3 s = SceneColAt(suv);
        float wR = (rb < 2.0) ? 1.0 : 0.0;
        float wG = (!(rb < 2.0) && (rb < 4.0)) ? 1.0 : 0.0;
        float wB = (rb >= 4.0) ? 1.0 : 0.0;
        float rowOn = (ra < 5.0) ? 1.0 : 0.0;
        col = float3(s.r * wR, s.g * wG, s.b * wB) * rowOn;
    }
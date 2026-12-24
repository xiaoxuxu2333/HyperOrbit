    if (gneon_on > 0.5 && gneon_fade > 0.0005 && InFilterPass(copy_mode)) {
        float luma = dot(col, float3(0.2126, 0.7152, 0.0722));
        luma = gneon_switch * (1.0 - 2.0 * luma) + luma;
        float r = saturate(luma * 1.3 + 0.1);
        float gt = abs(0.43 - luma) * 1.7;
        float g = saturate(gt * gt);
        float b = saturate(luma * -1.7 + 1.7);
        col = lerp(col, float3(r, g, b), gneon_fade);
    }
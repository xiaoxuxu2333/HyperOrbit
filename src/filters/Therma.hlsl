    if (gtherma_on > 0.5 && gtherma_fade > 0.0005 && InFilterPass(copy_mode)) {
        float luma = dot(col, float3(0.2126, 0.7152, 0.0722));
        luma = gtherma_switch * (1.0 - 2.0 * luma) + luma;
        float rx = saturate(luma * 2.857143);
        float r = rx * rx * (3.0 - 2.0 * rx) + luma * 0.5;
        float gy = saturate((luma - 0.5) * 2.0);
        float g = gy * gy * (3.0 - 2.0 * gy);
        float b = max(1.0 - luma * 1.7, luma * 7.0 - 6.0);
        float sc = (luma > 0.0 ? pow(luma, 1.5) : 0.0) * 0.8 + 0.2;
        float3 grad = saturate(float3(r, g, b) * sc);
        col = lerp(col, grad, gtherma_fade);
    }
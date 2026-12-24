    if (thr_on > 0.5) {
        float lum_t = dot(col, float3(0.33, 0.33, 0.33));
        float xt = saturate((lum_t - thr_val) * 999.999939);
        col = xt * xt * (3.0 - 2.0 * xt);
    }
    if (cbleach_on > 0.5) {
        float3 bc = col;
        float  bl = dot(float3(0.25, 0.65, 0.10), bc);
        float  bk = saturate((bl - 0.45) * 10.0);
        float3 bs = 1.0 - 2.0 * (1.0 - bl) * (1.0 - bc);
        float3 bb = lerp(2.0 * bc * bl, bs, bk);
        col = saturate(bc * (1.0 - cbleach_val) + cbleach_val * bb);
    }
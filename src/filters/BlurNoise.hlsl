    if (bnoise_on > 0.5) {
        int   bn = (int)bnoise_level;
        float bf = round(bnoise_level);
        float2 bstp = float2(bnoise_lx, bnoise_ly) * float2(inv_w, inv_h);
        if (bn > 0 && bf > 1.0) {
            float2 bbase = i.uv - bstp * 0.5;
            float2 binc  = bstp / (bf - 1.0);
            float  bt    = frac(bnoise_time);
            float  bnz   = frac(sin(dot(i.uv + bt.xx, float2(12.9898, 78.233))) * 43758.546875) - 0.5;
            float2 bp = bbase + bnz * binc;
            float3 bacc = SceneColAt(clamp(bp, 0.0, 1.0));
            [loop] for (int bk = 1; bk < bn; ++bk) {
                bp += binc;
                bacc += SceneColAt(clamp(bp, 0.0, 1.0));
            }
            col = bacc / bf;
        }
    }
    if (lap_fade > 0.0001) {
        float3 lacc = SceneColAt(i.uv) * 16.0;
        const float2 loff[16] = {
            float2(-2.0,  0.0), float2(-2.0,  1.0), float2( 0.0,  1.0), float2(-2.0,  2.0),
            float2(-1.0, -2.0), float2(-1.0, -1.0), float2( 0.0, -1.0), float2( 1.0, -2.0),
            float2(-1.0,  0.0), float2( 0.0, -2.0), float2( 0.0,  2.0), float2( 2.0,  0.0),
            float2( 1.0, -1.0), float2( 1.0,  0.0), float2( 2.0, -1.0), float2( 2.0, -2.0)
        };
        [unroll] for (int li = 0; li < 16; li++)
            lacc -= SceneColAt(i.uv + loff[li] * float2(inv_w, inv_h));
        float3 lout = saturate(lacc);
        if (lacc.r + lacc.g + lacc.b < 2.4) lout = 0.0;
        col = lerp(col, lout, saturate(lap_fade));
    }
    if (static_on > 0.5 && IsFinalPass(copy_mode)) {
        float2 uvs = float2(i.uv.x + static_time * 10.0, i.uv.y - static_time * 0.5);
        float3 nzs = gStaticNoise.Sample(gNoiseSamp, uvs).rgb;
        col.rgb = lerp(col.rgb, nzs, static_fade);
    }
    if (fly_on > 0.5) {
        float2 uvU = float2(i.uv.x, 1.0 - i.uv.y);
        float2 q = (uvU - 0.5) / fly_value4;
        float4 o1 = (abs(fly_value4) < 1e-6)
            ? float4(0.60644263, 0.59471946, 0.47800531, 1.0)
            : gFly.Sample(gFlySamp, float2(q.x, 1.0 - q.y));
        float4 o2 = gFly.Sample(gFlySamp, i.uv);
        float k = fly_fade * (1.0 - o2.z) + o2.z;
        float2 off = float2(1.0 - o1.y, o1.x) * k - uvU;
        float2 uv2 = fly_dist * off + uvU;   // 参数扫描：权重是 Distortion 不是 Fade
        col = SceneColAt(float2(uv2.x, 1.0 - uv2.y));
    }
    if (fly_on > 0.5) {
        float2 uvU = float2(i.uv.x, 1.0 - i.uv.y);
        float2 q = (uvU - 0.5) / 1.0;   // 实测最优（0.25→766, 1.0→226, 3.3→288, 3.3+去v翻转→523）
        float4 o1 = gFly.Sample(gFlySamp, q);
        float4 o2 = gFly.Sample(gFlySamp, uvU);
        float k = fly_value4 * (1.0 - o2.z) + o2.z;
        float2 off = float2(1.0 - o1.y, o1.x) * k - uvU;
        float2 uv2 = fly_dist * off + uvU;   // 参数扫描：权重是 Distortion 不是 Fade
        col = SceneColAt(float2(uv2.x, 1.0 - uv2.y));
    }
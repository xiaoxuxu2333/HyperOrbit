    if (tvn_on > 0.5 && IsFinalPass(copy_mode)) {
        // uv 溢出要循环（电视卷动），不能用 CLAMP：原版画面在 _TimeX 推进时仍然完整、只被撕裂
        float2 uv2 = float2(i.uv.x + tvn_time * 10.0, i.uv.y - tvn_time * 0.5);
        // 6.210：**必须取合成后的画面**（前景 over 背景层），不能只采样 gScene。
        // 原版 Noise_TV_3 是最后一段 Blit，输入是已经合成好的整屏；分层（HOM 背景累积）后
        // 只取 gScene 会把背景层整块丢掉 —— 实测 86.563 连"背景清成纯蓝"都不影响输出，
        // 说明这一句就是背景层消失的真正原因（不是黑罩、不是黑罩混合方式）。
        // 6.255：noise 的 main 必须取**链上当前结果**。原版 Noise_TV_3 与 VideoBloom 同为相机组件，
        //   `_MainTex` 就是上一步的输出（含 bloom 加回）；旧实现固定取 `SceneColAt(uv2)`，
        //   等于把刚加回的 bloom 整块丢掉 —— 86.708 实测：AddBloom 内部算出的增量是 16/255，
        //   最终画面只多出 4.8/255（0.29×，正好等于 noise 的 (w+additive) 混合权重）。
        float4 mcol = float4(((copy_mode > 6.5 && copy_mode < 7.5) ? col.rgb : SceneColAt(uv2)), 1.0);
        float2 uvn = float2(uv2.x + mcol.r * tvn_dist * 0.03125, uv2.y);
        float4 nz = gNoise.Sample(gNoiseSamp, uvn);
        // shader 原文就是 lerp(noise, main, _Value)：_Value(=Fade)=100 → 原画面，
        // _Value2(=Fade_Additive) 再把主画面加回来。**不要改成 (1+Fade)**：
        // 谱面 floor 2 有一条 `Fade=100, Additive=0` 的开启事件（我们 t=52.125），
        // 原版 52.1 那一帧是亮的（均值 133.4），只有 w=Fade=1 → 恒等才能对上；
        // 用 (1+Fade) 会变成 2*main-noise，实测整帧压到 2.1（纯黑），明显错误。
        // Fade 可负：floor 6718 的 Noise_TV_2 用 -100 → w=-1 → lerp(noise,main,-1)=2*noise-main（高反差雪花）
        float w = clamp(tvn_fade, -1.0, 1.0);
        if (show_bloom > 0.15 && show_bloom < 0.17) return float4(nz.rgb, 1.0);      // 0.16 只看 noise
        if (show_bloom > 0.18 && show_bloom < 0.20) return float4(mcol.rgb, 1.0);    // 0.19 只看 main
        col = float4(lerp(nz.rgb, mcol.rgb, w) + tvn_add * mcol.rgb, 1.0);
    }
    if (tvn_on > 0.5 && IsFinalPass(copy_mode)) {
        // 6.752：原版 CameraFilterPack_Noise_TV_2 与 CameraFilterPack_Noise_TV_3 同一 PS（9 条 asm 指令）：
        //   n = tex(Texture2, uv + TimeX*(10, 0.5))
        //   m = tex(_MainTex, uv + (n.r*Fade_Distortion*0.03125, 0))
        //   out = m + Fade*(n - m) + Fade_Additive*n   （Fade 不 clamp）
        //   Fade=1 → 满屏噪波；Fade=0, Add=0 → 原画面恒等。
        float2 uvn = float2(i.uv.x + tvn_time * 10.0, i.uv.y - tvn_time * 0.5);
        float4 nz = (tvn_tex_sel > 0.5) ? gNoise2.Sample(gNoiseSamp, uvn) : gNoise.Sample(gNoiseSamp, uvn);
        float2 m_uv = float2(i.uv.x + nz.r * tvn_dist * 0.03125, i.uv.y);
        // 主画面取链上当前结果（copy_mode 6.5..7.5 保留 bloom 链专用分支），不再乘 tvn_add 到 mcol
        float4 mcol = float4(((copy_mode > 6.5 && copy_mode < 7.5) ? col.rgb : SceneColAt(m_uv)), 1.0);
        if (show_bloom > 0.15 && show_bloom < 0.17) return float4(nz.rgb, 1.0);      // 0.16 只看 noise
        if (show_bloom > 0.18 && show_bloom < 0.20) return float4(mcol.rgb, 1.0);    // 0.19 只看 main
        col = mcol + tvn_fade * (nz - mcol) + tvn_add * nz;
    }

    if (fmod(ws_flags, 2.0) > 0.5 && IsFinalPass(copy_mode)) {
        float sm_h = floor(ws_h / 1000.0);
        float size_h = ws_h - sm_h * 1000.0 - 1.0;
        // 2026-12-17：组件缺省（谱里不给 filterProperties）时 Size 原样进 shader，A=0
        //   ⇒ t=sat((d-0)/(-B))=0 ⇒ 整幅乘 0，原版实测整帧全黑（mean 0.000）。
        //   旧的 0.55 兜底会让画面完全不遮，与真值相反。
        float Xh = (size_h > 0.0) ? (size_h * 0.01) : 0.0;
        float Yh = (sm_h > 0.0) ? (sm_h * 0.01) : 0.0004;
        float dh = 1.41421356 * abs(i.uv.y - 0.5);
        float t = saturate((Xh - dh) / max(Yh, 1e-4));
        col *= t * t * (3.0 - 2.0 * t);
    }
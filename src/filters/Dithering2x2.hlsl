    if (cdith_on > 0.5) {
        int   dn = (int)cdith_level;
        float df = round(cdith_level);          // asm: round_z(_Level) 当除数，ftoi 当循环上界
        float2 stp = float2(cdith_lx, cdith_ly) * float2(inv_w, inv_h);
        if (dn > 0 && df > 1.0) {
            float2 dbase = i.uv - stp * 0.5;
            float2 dinc  = stp / (df - 1.0);
            int2  dip = int2(i.uv * float2(1.0 / inv_w, 1.0 / inv_h));
            // 对照实验（2026-12-18）：dither 置 0 ⇒ mean|d| 3.811 -> 3.889、dR -0.008 -> -0.107
            //   ⇒ 0.75 那 1/4 像素的偏移是真值，必须保留。
            float ddith = (((dip.x & 1) == 0) && ((dip.y & 1) == 0)) ? 0.75 : 0.0;
            float2 dp = dbase + ddith * dinc;
            float3 dacc = SceneColAt(clamp(dp, 0.0, 1.0));
            [loop] for (int dk = 1; dk < dn; ++dk) {
                dp += dinc;
                dacc += SceneColAt(clamp(dp, 0.0, 1.0));
            }
            col = dacc / df;
        }
    }
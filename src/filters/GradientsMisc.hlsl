    if (g2_on > 0.5 && g2_fade > 0.0005 && InFilterPass(copy_mode)) {
        float lum2 = dot(col, float3(0.2126, 0.7152, 0.0722));
        float L = g2_switch * (1.0 - 2.0 * lum2) + lum2;
        int kind = (int)g2_kind;
        float3 grad = col;
        if (kind == 1) {
            // gansi_01.asm：8/4/2 三级量化，再减 2*q/2 ⇒ 每通道 -1/0/+1。
            //   28 个色块实测真值：asm 里的 round_ni 在原版驱动上表现**向零取整**（trunc），
            //   不是四舍五入（如 L=0.949 → 8L=7.59 → q=7 而非 8；4L=3.796 → q=3 而非 4；
            //   q2=trunc(1.5)=1 而非 2）。按实测落 trunc。
            float3 q1 = trunc(L * float3(8.0, 4.0, 2.0));
            float3 q2 = trunc(q1 * 0.5);
            grad = q1 - 2.0 * q2;
        } else if (kind == 2) {
            // gdes_01.asm：低段多项式 + 高段 sqrt/smoothstep 两支，movc 按 0.4 < L 选择
            float p = max(0.8 - 20.0 * L, 0.0);
            float3 low = float3(-0.7, p, 0.0) + float3(0.85, 0.45, 0.5);
            float w = 2.5 * L;
            low = w * w * low + float3(0.7, 0.3, 0.0);
            float t = L - 0.4;
            float u = saturate(2.0 * t);
            float s = u * u * (3.0 - 2.0 * u);
            float z = sqrt(saturate(1.0 - 1.666667 * t));
            float3 hi = sqrt(float3(z * (1.0 - s), z * (1.0 - 0.2 * s), 1.0));
            float m = saturate((1.0 - abs(t)) * 1.5);
            float3 g0 = (0.4 < L) ? hi : low;
            g0 = min(g0, 1.0);
            grad = g0 * m;          // asm 末尾：out = c + Fade*(g*m - c)，与通用 lerp 等价
        } else if (kind == 3) {
            // gfire_01.asm：exp(log(min(L*1.02,1))*(1.7,25,100)) 与 a^5*0.06 取大
            float lg = log(min(L * 1.02, 1.0));
            float3 e = exp(lg * float3(1.7, 25.0, 100.0));
            float a = max(1.0 - abs(L - 0.35), 0.0);
            float a2 = a * a;
            float k = a * a2 * a2 * 0.06;
            grad = max(k.xxx, e);
        } else if (kind == 4) {
            // ghue_01.asm：Hue 条带
            float3 tt = frac(L + float3(1.0, 0.666667, 0.333333));
            tt = tt * 6.0 - 3.0;
            grad = saturate(abs(tt) - 1.0);
        } else if (kind == 5) {
            // gstripe_01.asm：32 级条纹，奇数级 0.8 / 偶数级 1.0（标量 -> 三通道）
            //   与 Ansi 同：量化步用 trunc（实测真值），不是 round。
            float q = trunc(L * 32.0);
            float q2 = trunc(q * 0.5);
            float r = q - 2.0 * q2;
            grad = (r * 0.2 + 0.8).xxx;
        } else if (kind == 6) {
            // gtech_01.asm：exp(log(L+0.01)*(120,10,180))
            grad = exp(log(L + 0.01) * float3(120.0, 10.0, 180.0));
        }
        col = lerp(col, grad, g2_fade);
    }
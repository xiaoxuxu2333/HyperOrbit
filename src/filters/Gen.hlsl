    if (gen_kind > 0.5) {
        int gk = int(gen_kind + 0.5);
        float2 uv_u = float2(i.uv.x, 1.0 - i.uv.y);
        float2 res = float2(1.0 / max(inv_w, 1e-6), 1.0 / max(inv_h, 1e-6));
        switch (gk) {
            case 1: { // Distortion_Aspiration
                float val = 1.0 - gp0;
                float2 d = uv_u - float2(gp1, gp2);
                float2 dn = d * rsqrt(max(dot(d, d), 1e-12));
                float2 r0 = uv_u + dn * val;
                float2 xm = r0 - 1.0;
                float rx = (r0.x > 1.0) ? (2.0 - r0.x) : r0.x;
                float zx = (r0.x > 1.0) ? (-xm.x) : 0.0;
                if (rx < 0.0) { float r1w = rx + 1.0; zx = zx - (2.0 - r1w) + 1.0; rx = 1.0 - r1w; }
                float ry = (r0.y > 1.0) ? (2.0 - r0.y) : r0.y;
                float zy = (r0.y > 1.0) ? (-xm.y) : zx;
                if (r0.y > 1.0) zy = (-xm.y) + zx;
                if (ry < 0.0) { float r0w = ry + 1.0; zy = zy - (2.0 - r0w) + 1.0; ry = 1.0 - r0w; }
                col = SceneColAt(float2(rx, 1.0 - ry)) - abs(2.0 * zy);
                break;
            }
            case 2: { // Distortion_BlackHole
                float2 c = float2(gp0 * 0.5 + 0.5, -gp1 * 0.5 + 0.5) * res;
                float d = length(c - uv_u * res);
                float r0x = saturate(d * 0.005 - gp2);
                float r0y = 1.0 - saturate(d * 0.002 - gp2);
                float a = r0x - r0y;
                float2 u2 = uv_u + (1.0 - a);
                col = SceneColAt(float2(u2.x, 1.0 - u2.y)) * a;
                break;
            }
            case 3: { // Distortion_Water_Drop
                float n = floor(gp3 + 0.5) + 3.0;
                float2 c = float2(gp0 * 0.5 + 0.5, -gp1 * 0.5 + 0.5);
                float2 dir = uv_u - c;
                float dist = length(dir);
                float2 dn = dir * rsqrt(max(dot(dir, dir), 1e-12));
                float w = (sin(n * dist * 8.0 - 5.0 * gen_time) + 1.0) * 0.5 - 0.3;
                float off = (w * w * w * gp2 * 0.333333) / (dist * 5.0 + 1.0);
                float2 u2 = uv_u - dn * off;
                col = SceneColAt(float2(u2.x, 1.0 - u2.y));
                break;
            }
            case 4:   // Vision_Aura
            case 5: { // Vision_AuraDistortion（6.535 反汇编定案 ⇒ 与 Aura 共用块 + 末尾 7 条分岔）
                // 6.534 命名勘误（真值 temp\audit\ctor_scan_main_6534.md §2）：这两支组件 IL 的
                //   SetColor 属性名是 **"_Value2"**（颜色），不是 "Color"/"_Color"；我方走通用
                //   CB 槽 gc0（颜色）/gp*（float），映射与属性名无关 ⇒ 逻辑不变，仅更正注释口径。
                // 6.531 勘误（真值 va_01.asm L27-113 逐指令，四象限 atan 多项式 ≈ atan2 保留内建）：
                //   mask = sat(cos(2·r1x + a + cos(6a))·0.68 + 40·r·Twist − 3)   ← 原先 sin 且相位项不同
                //   r1x  = Speed·TimeX（cb0[2].x·cb0[4].z = gp3·gen_time）
                //   外循环 k = 0,1,2（原先 3,4,5）
                //   q = p + 0.2·cos(a·k + r1x)（原先 sin(p + fk + a2·fk + tx)，函数与参数都错）
                //   cell = round(g)（原先 floor）；邻域哈希 cos(cell + off + r1x)
                //   权重系数 cos(q·(14.234,16.233999))（原先 sin）
                float2 p = uv_u - float2(gp1, gp2);
                float a = atan2(p.y, p.x);
                float r = length(p);
                float r1x = gp3 * gen_time;
                float mask = saturate(cos(2.0 * r1x + a + cos(a * 6.0)) * 0.68 + (r * gp0 * 40.0 - 3.0));
                float a2 = a - r * gp0;
                float acc = 0.0;
                for (int k = 3; k < 6; ++k) {
                    float fk = float(k);
                    float2 q = p + 0.2 * cos(p + fk + a2 * fk + r1x);
                    float2 g = abs(q) * 10.0;
                    float2 f = frac(g) - 0.5;
                    float2 cell = floor(g);
                    float dmin = 1.0;
                    for (int ix = -1; ix <= 1; ++ix) {
                        for (int iy = -1; iy <= 1; ++iy) {
                            float2 off = float2(ix, iy);
                            float2 h2 = cos(cell + off + gen_time);
                            float h = h2.x + h2.y;
                            dmin = min(dmin, length(f + h * 0.3 - off));
                        }
                    }
                    float2 m2 = cos(q * float2(14.234, 16.233999));
                    acc += dmin * ((m2.x + m2.y) * 0.4 + 0.7);
                }
                float3 aura = acc * float3(gc0_r, gc0_g, gc0_b) * mask;
                if (gk == 4) {
                    // va_01.asm L110-113：o0 = 原始采样 + mask·acc·Color·α
                    col = col + aura * gc0_a;
                } else {
                    // 6.535 反汇编定案（temp\evidence\shaders\vision_auradistortion_01.asm，PS 92 条指令；
                    //   报告 temp\audit\evidence_6535_aura_distortion.md §3.2/§4.1）：L27–109 共 83 条与
                    //   va_01.asm **逐指令相同**，只有末段 7 条（L110-116）分岔：
                    //     s  = mask·acc·(Color.r + Color.g + Color.b)     ← L110-113，三通道**先求和**
                    //     uv += s·(1/3)  **x/y 同一标量**                  ← L114
                    //     o0 = tex(uv)                                    ← L115-116，**不再加 aura 颜色**
                    //   与 va_01 的 `o0 = 场景 + mask·acc·Color·α` 是两条不同的合成方向。
                    //   ⇒ 我方下式与其数值等价（aura 已含 mask/Color；off 三通道均值 = s/3）：
                    //     off = (aura.x+aura.y+aura.z)/3 ；u2 = uv_u + off ；再采样（down-space 取 1−y）。
                    //   ⚠ 唯一未对拍项：asm 在 v0（up-space）上做 `v0.y += δ`，我方 down-space 先加后翻转；
                    //     若日后拿到原版帧发现纵向 bulge 反向，只把 y 改 `−off`（x 不变）。
                    float off = (aura.x + aura.y + aura.z) * 0.333333;
                    float2 u2 = uv_u + off;
                    col = SceneColAt(float2(u2.x, 1.0 - u2.y));
                }
                break;
            }
            case 6: { // Vision_Crystal
                float3 t3 = time_sec + float3(0.07, 0.14, 0.21);
                float3 c3 = cos(t3) + gp0;
                float2 u2 = uv_u + float2(gp1, gp2);
                float2 d = u2 - 0.5;
                float r = max(length(d), 1e-6);
                float2 dn = d / r;
                float3 s3 = sin(r * 9.0 - t3 * 2.0);
                float2 px = u2 + dn * (c3.x * abs(s3.x));
                float2 py = u2 + dn * (c3.y * abs(s3.y));
                float2 pz = u2 + dn * (c3.z * abs(s3.z));
                px = float2(px.x >= 0 ? frac(px.x) : -frac(-px.x), px.y >= 0 ? frac(px.y) : -frac(-px.y)) - 0.5;
                py = float2(py.x >= 0 ? frac(py.x) : -frac(-py.x), py.y >= 0 ? frac(py.y) : -frac(-py.y)) - 0.5;
                pz = float2(pz.x >= 0 ? frac(pz.x) : -frac(-pz.x), pz.y >= 0 ? frac(pz.y) : -frac(-pz.y)) - 0.5;
                float3 addc = 0.01 / max(float3(length(abs(px)), length(abs(py)), length(abs(pz))), 1e-6);
                col = (col + addc) / r;
                break;
            }
            case 7: { // Vision_Drost
                float2 p = uv_u - 0.5;
                float a = atan2(p.x, p.y);
                float f = frac((a + 3.1415) * 0.15916 + gen_time * gp1);
                float3 acc = 0.0;
                for (int k = 0; k < 4; ++k) {
                    float2 q = p * (float(k) - f) + 0.5;
                    if (q.x >= 0.0 && q.y >= 0.0 && q.x <= 1.0 && q.y <= 1.0) {
                        acc = SceneColAt(float2(q.x, 1.0 - q.y));
                    }
                }
                float r = length(0.5 - uv_u);
                float s = saturate((r - gp0) * (-4.0));
                float m = 1.0 - s * s * (3.0 - 2.0 * s);
                col = lerp(col, acc, m);
                break;
            }
            case 8: { // Vision_Plasma
                float4 r1 = gen_time * float4(0.33, 0.924, 0.66, 0.561);
                float cx = sin(uv_u.x * 8.792 + r1.y) * 0.5 + 0.5;
                float v0 = (cos(length(uv_u - float2(cx, 0.5)) * 5.6) + 1.0) * 0.5;
                float v1 = cos(dot(uv_u, uv_u) * 4.62 + r1.x);
                float v2 = cos(length(uv_u - float2(cos(r1.z) * 1.6, sin(r1.w))) * 1.3);
                float sum = (v0 + v1 + v2) / max(gp2, 1e-6);
                float3 c3 = (sin(sum * 6.28 + gen_time * float3(1.1385, 1.0395, 0.4158)) + 1.0) * float3(0.5, 0.5, 0.4);
                float r = length(0.5 - uv_u);
                float s = saturate((r - gp0) / (-0.05 - gp1));
                float m = 1.0 - s * s * (3.0 - 2.0 * s);
                col = lerp(col, c3, m);
                break;
            }
            case 9:   // Vision_Warp
            case 10: { // Vision_Warp2
                float r = length(uv_u - 0.5);
                float z = sin((r - gen_time * 0.333333) * 5.0);
                z = z * z;
                float w = z * 99.999992;
                float s = (z <= 0.001) ? 1.0 : abs(sin(w) / w);
                float t = saturate((r - gp0) / (-0.05 - gp1));
                float m = 1.0 - t * t * (3.0 - 2.0 * t);
                if (gk == 9) {
                    col = lerp(col, float3(s, s, s), m);
                } else {
                    float2 u2 = uv_u - (s * m) * gp2;
                    col = SceneColAt(float2(u2.x, 1.0 - u2.y));
                }
                break;
            }
            case 11: { // AAA_SuperHexagon
                float2 ppx = uv_u * res;
                float hs = res.x * gp0;
                float r1y = hs * 0.010825, r1z = hs * 0.009375, r1w = hs * 0.010825;
                float3 d3 = float3(ppx.y / r1z, ppx.x / r1y, ppx.y / r1z);
                float2 f2 = float2(d3.y >= -d3.y ? frac(abs(d3.y)) : -frac(abs(d3.y)),
                                   d3.z >= -d3.z ? frac(abs(d3.z)) : -frac(abs(d3.z)));
                float3 c3 = floor(d3);
                float2 fm = float2(r1w, r1z) * f2;
                float s1 = hs * 0.00625, s2 = hs * 0.003125, s3 = hs * 0.005413;
                float sl = s2 / s3;
                float r3y = fm.x * sl;
                bool c_lt = fm.y < (r3y - s2);
                bool3 c_xyz = bool3(fm.y < (s2 - r3y), fm.y < r3y, fm.y < (s1 - r3y));
                bool c_x = s3 < fm.x;
                float4 r4 = float4(c3.y - 1.0, c3.z - 1.0, c3.y - 1.0, c3.z);
                float r5z = c_xyz.z ? r4.y : c3.z;
                float2 r5xy = float2(c3.y, c3.z - 1.0);
                float2 r3yz = c_xyz.y ? r5xy : r4.zw;
                float2 r0zw = c_x ? float2(r5xy.x, r5z) : r3yz;
                float r2w = c_lt ? r4.y : c3.z;
                float2 r2yz = c_xyz.x ? r4.xy : float2(c3.y, r2w);
                float hmod = (c3.x * 0.5 >= -(c3.x * 0.5)) ? frac(abs(c3.x * 0.5)) : -frac(abs(c3.x * 0.5));
                float2 hx = (hmod > 0.0) ? r2yz : r0zw;
                float hx_m = (hx.y * 0.5 >= -(hx.y * 0.5)) ? frac(abs(hx.y * 0.5)) : -frac(abs(hx.y * 0.5));
                float2 hpos = float2(2.0 * (hx.x - hx_m) * s3, hx.y * r1z) + float2(hs * 0.010825, hs * 0.00625);
                float2 hd = hpos - ppx;
                float3 hcol = SceneColAt(clamp(float2(hpos.x / res.x, 1.0 - hpos.y / res.y), 0.0, 1.0));
                float3 bcol = float3(gc0_r, gc0_g, gc0_b);
                float3 fcol = float3(gc1_r, gc1_g, gc1_b);
                float hdist = max(abs(hd.x), dot(abs(hd), float2(0.5, 0.866025)));
                float b0 = s1 * gp1 - 1.0;
                float b1 = s1 * gp1 - b0;
                float bt = saturate((hdist * 1.154701 - b0) / max(b1, 1e-6));
                float bm = 1.0 - bt * bt * (3.0 - 2.0 * bt);
                float3 hex_c = lerp(bcol, hcol, bm);
                float2 du = uv_u - 0.5;
                float r2d = 2.0 * (du.x * du.x) * (du.y * du.y) + 0.833333;
                float2 bv = (du * 1.2) * r2d;
                float2 buv = bv + 0.5;
                float2 bv2 = 1.0 - (bv * bv) * 1.804371;
                float bvig = 2.0 * bv2.x * bv2.y;
                float sp = gen_time * 0.25 + buv.x + 0.5;
                float spf = saturate(((sp >= -sp) ? frac(abs(sp)) : -frac(abs(sp))) * 2.0);
                float spm = 1.0 - spf * spf * (3.0 - 2.0 * spf) * 0.5;
                float3 top = (spm + hex_c) * fcol;
                float sy = buv.y * 10.0 + gen_time;
                float syf = ((sy >= -sy) ? frac(abs(sy)) : -frac(abs(sy))) + 12.0;
                float2 sc2 = sin(gen_time * float2(0.333333, 0.2)) * 0.5 + buv.y;
                float3 sbg = SceneColAt(clamp(float2(sc2.x, 1.0 - sc2.y), 0.0, 1.0));
                float3 den = (sbg + syf * 0.076923) * 0.5;
                float3 calc = (top / max(den, 1e-4)) / max(bvig, 1e-4);
                float spotd = length(float2(gp5, gp6) - buv) - gp4;
                float st = saturate(spotd / max(gp3 * 0.15, 1e-6));
                float sm = 1.0 - st * st * (3.0 - 2.0 * st);
                float3 outc = lerp(calc, col, sm);
                col = lerp(outc, col, 1.0 - gp2);
                break;
            }
            case 12: { // Special_Bubble
                float2 p2 = (uv_u * 2.0 - 1.0) * 2.0 - float2(gp0, gp1);
                float4 t1 = gen_time * float4(9.0, 3.0, 5.7, 1.9);
                float2 c1 = cos(t1.yw);
                float4 s1 = sin(t1);
                float2 dx1 = s1.xz * float2(0.15, 0.2) + p2.x;
                float2 dy1 = c1 * 0.8 + p2.y;
                float2 d1 = sqrt(dx1 * dx1 + dy1 * dy1);
                float acc = s1.y / d1.x + s1.w / d1.y;
                float4 t2 = gen_time * float4(1.8, 0.6, 3.9, 1.3);
                float2 c2 = cos(t2.yw);
                float4 s2 = sin(t2);
                float2 dx2 = s2.xz * float2(0.17, 0.14) + p2.x;
                float2 dy2 = c2 * float2(0.4, 0.6) + p2.y;
                float2 d2 = sqrt(dx2 * dx2 + dy2 * dy2);
                acc += s2.y / d2.x + s2.w / d2.y;
                float t3y = cos(gen_time * 1.8) * 0.5 + p2.y;
                float t3x = sin(gen_time * 5.4) * 0.14 + p2.x;
                acc += sin(gen_time * 1.8) / sqrt(t3x * t3x + t3y * t3y);
                float2 u2 = uv_u * 0.8 - acc * gp2 * 0.03125;
                col = SceneColAt(clamp(float2(u2.x, 1.0 - u2.y), 0.0, 1.0));
                break;
            }
            case 13: { // Retro_Loading
                float r0x = (floor(gen_time + 1.0) + gp0 * gen_time * 50.0) * 0.000667;
                float f0 = r0x >= 0 ? frac(r0x) : -frac(-r0x);
                float f30 = f0 * 30.0;
                float bar_y = 30.0 - floor(f30);
                float bar_x = (f30 >= 0 ? frac(f30) : -frac(-f30)) * 50.0;
                float2 g = uv_u * float2(50.0, 30.0);
                float2 gi = floor(g);
                float mask_bar = min(((gi.y >= bar_y) ? 1.0 : 0.0) + ((gi.x >= bar_x) ? 0.0 : ((gi.y + 1.0 >= bar_y) ? 1.0 : 0.0)), 1.0);
                float sgn = (((gi.y * 0.5) >= 0 ? frac(gi.y * 0.5) : -frac(-(gi.y * 0.5))) >= 0.5) ? 1.0 : -1.0;
                float r0w = frac(cos(gi.y) * 10000.0);
                float2 ng = g + float2(-floor(gp0 * gen_time * 10.0) * sgn * r0w, 0.0);
                float mask_grid = ((frac(g.y) >= 0.1) && (frac(ng.x) >= 0.1)) ? 1.0 : 0.0;
                float h0 = frac(sin(dot(floor(ng), float2(12.9898, 78.233))) * 43758.546875) * mask_bar;
                float h1 = frac(sin(dot(floor(ng + float2(0.1, 0.0)), float2(12.9898, 78.233))) * 43758.546875) * mask_bar;
                float h2 = frac(sin(dot(floor(ng - float2(0.1, 0.0)), float2(12.9898, 78.233))) * 43758.546875) * mask_bar;
                float3 s3 = smoothstep(0.0, 1.0, min(float3(h1, h0, h2) * float3(h1, h0, h2) * 4.0, 1.0));
                float3 step_c = float3(s3.x >= 0.25 ? 1.0 : 0.0, s3.y >= 0.25 ? 1.0 : 0.0, s3.z >= 0.25 ? 1.0 : 0.0);
                col = col + step_c * mask_grid;
                break;
            }
            case 14: { // Atmosphere_Snow_8bits
        // 6.753：gp7>0.5 为 Legacy PixelSnow（CameraFilterPackLegacy_Atmosphere_Snow_8bits）精确 8 层 asm 分支。
        // SRC: CameraFilterPackLegacy_Atmosphere_Snow_8bits PS asm（140 指令，区别于高级 Atmosphere_Snow_8bits）
        if (true) {
            float TimeX = gen_time;
            float Thr = gp0;
            float Sz = gp1;
            float DirX = gp2;
            float y_up14 = 1.0 - i.uv.y;   // 6.755：_MainTex_TexelSize.y=1/1080>0 恒 false，movc 选原版 v0.y（向上 y_u）
            float Fade = gp3;
            float3 snow_col;
            {
                float v0 = ((y_up14 + y_up14) * DirX) * 1.600000 + (i.uv.x + i.uv.x);
                float v1 = v0 * 1.010000 + (TimeX * 0.020000);
                float v2 = y_up14 * 2.020000 + (TimeX * 0.501000);
                float v3 = v0 * 1.070000 + (TimeX * 0.020000);
                float v4 = y_up14 * 2.140000 + (TimeX * 0.501000);
                float v5 = (floor(((v3 + (-floor(v3))) * Sz))) * (12.989800) + (floor(((v4 + (-floor(v4))) * Sz))) * (78.233002);
                float v6 = (floor(((v1 + (-floor(v1))) * Sz))) * (12.989800) + (floor(((v2 + (-floor(v2))) * Sz))) * (78.233002);
                float v7 = sin(v6);
                float v8 = sin(v5);
                float v9 = frac((v7 * 13758.544922)) * Thr + -0.900000;
                float v10 = frac((v8 * 13758.544922)) * Thr + -0.900000;
                float v11 = saturate(v10 * 9.999998) * -2.000000 + 3.000000;
                float v12 = saturate(v9 * 9.999998) * -2.000000 + 3.000000;
                float4 v13 = float4(SceneColAt(i.uv), 1.0);
                float v14 = ((saturate(v9 * 9.999998) * saturate(v9 * 9.999998)) * v12) * ((-v13.x) + 1.000000) + v13.x;
                float v15 = ((saturate(v9 * 9.999998) * saturate(v9 * 9.999998)) * v12) * ((-v13.y) + 1.000000) + v13.y;
                float v16 = ((saturate(v9 * 9.999998) * saturate(v9 * 9.999998)) * v12) * ((-v13.z) + 1.000000) + v13.z;
                float v17 = ((saturate(v10 * 9.999998) * saturate(v10 * 9.999998)) * v11) * ((-v14) + 0.100000) + v14;
                float v18 = ((saturate(v10 * 9.999998) * saturate(v10 * 9.999998)) * v11) * ((-v15) + 1.000000) + v15;
                float v19 = ((saturate(v10 * 9.999998) * saturate(v10 * 9.999998)) * v11) * ((-v16) + 1.000000) + v16;
                float v20 = TimeX * 0.050000 + v0;
                float v21 = TimeX * 0.500000 + (y_up14 * 2.000000);
                float v22 = (floor(((v20 + (-floor(v20))) * Sz))) * (12.989800) + (floor(((v21 + (-floor(v21))) * Sz))) * (78.233002);
                float v23 = sin(v22);
                float v24 = frac((v23 * 13758.544922)) * Thr + -0.900000;
                float v25 = saturate(v24 * 9.999998) * -2.000000 + 3.000000;
                float v26 = ((saturate(v24 * 9.999998) * saturate(v24 * 9.999998)) * v25) * ((-v17) + 1.000000) + v17;
                float v27 = ((saturate(v24 * 9.999998) * saturate(v24 * 9.999998)) * v25) * ((-v18) + 1.000000) + v18;
                float v28 = ((saturate(v24 * 9.999998) * saturate(v24 * 9.999998)) * v25) * ((-v19) + 1.000000) + v19;
                float v29 = v0 * 0.900000 + (TimeX * 0.020000);
                float v30 = y_up14 * 1.800000 + (TimeX * 0.510000);
                float v31 = v0 * 0.750000 + (TimeX * 0.070000);
                float v32 = y_up14 * 1.500000 + (TimeX * 0.493000);
                float v33 = (floor(((v29 + (-floor(v29))) * Sz))) * (12.989800) + (floor(((v30 + (-floor(v30))) * Sz))) * (78.233002);
                float v34 = (floor(((v31 + (-floor(v31))) * Sz))) * (12.989800) + (floor(((v32 + (-floor(v32))) * Sz))) * (78.233002);
                float v35 = sin(v34);
                float v36 = frac((v35 * 13758.544922)) * Thr + -0.900000;
                float v37 = sin(v33);
                float v38 = frac((v37 * 13758.544922)) * Thr + -0.900000;
                float v39 = saturate(v38 * 9.999998) * -2.000000 + 3.000000;
                float v40 = ((saturate(v38 * 9.999998) * saturate(v38 * 9.999998)) * v39) * ((-v26) + 1.000000) + v26;
                float v41 = ((saturate(v38 * 9.999998) * saturate(v38 * 9.999998)) * v39) * ((-v27) + 1.000000) + v27;
                float v42 = ((saturate(v38 * 9.999998) * saturate(v38 * 9.999998)) * v39) * ((-v28) + 1.000000) + v28;
                float v43 = saturate(v36 * 9.999998) * -2.000000 + 3.000000;
                float v44 = (v43 * (saturate(v36 * 9.999998) * saturate(v36 * 9.999998))) * ((-v40) + 1.000000) + v40;
                float v45 = (v43 * (saturate(v36 * 9.999998) * saturate(v36 * 9.999998))) * ((-v41) + 1.000000) + v41;
                float v46 = (v43 * (saturate(v36 * 9.999998) * saturate(v36 * 9.999998))) * ((-v42) + 1.000000) + v42;
                float v47 = v0 * 0.500000 + (TimeX * 0.030000);
                float v48 = y_up14 * 1.000000 + (TimeX * 0.504000);
                float v49 = v0 * 0.300000 + (TimeX * 0.020000);
                float v50 = y_up14 * 0.600000 + (TimeX * 0.497000);
                float v51 = (floor(((v47 + (-floor(v47))) * Sz))) * (12.989800) + (floor(((v48 + (-floor(v48))) * Sz))) * (78.233002);
                float v52 = (floor(((v49 + (-floor(v49))) * Sz))) * (12.989800) + (floor(((v50 + (-floor(v50))) * Sz))) * (78.233002);
                float v53 = sin(v52);
                float v54 = frac((v53 * 13758.544922)) * Thr + -0.950000;
                float v55 = sin(v51);
                float v56 = frac((v55 * 13758.544922)) * Thr + -0.940000;
                float v57 = saturate(v56 * 16.666666) * -2.000000 + 3.000000;
                float v58 = ((saturate(v56 * 16.666666) * saturate(v56 * 16.666666)) * v57) * ((-v44) + 1.000000) + v44;
                float v59 = ((saturate(v56 * 16.666666) * saturate(v56 * 16.666666)) * v57) * ((-v45) + 1.000000) + v45;
                float v60 = ((saturate(v56 * 16.666666) * saturate(v56 * 16.666666)) * v57) * ((-v46) + 1.000000) + v46;
                float v61 = saturate(v54 * 19.999996) * -2.000000 + 3.000000;
                float v62 = (v61 * (saturate(v54 * 19.999996) * saturate(v54 * 19.999996))) * ((-v58) + 1.000000) + v58;
                float v63 = (v61 * (saturate(v54 * 19.999996) * saturate(v54 * 19.999996))) * ((-v59) + 1.000000) + v59;
                float v64 = (v61 * (saturate(v54 * 19.999996) * saturate(v54 * 19.999996))) * ((-v60) + 1.000000) + v60;
                float v65 = v0 * 0.100000 + (TimeX * 0.000000);
                float v66 = y_up14 * 0.200000 + (TimeX * 0.510000);
                float v67 = v0 * 0.030000 + (TimeX * 0.000000);
                float v68 = y_up14 * 0.060000 + (TimeX * 0.523000);
                float v69 = (floor(((v65 + (-floor(v65))) * Sz))) * (12.989800) + (floor(((v66 + (-floor(v66))) * Sz))) * (78.233002);
                float v70 = (floor(((v67 + (-floor(v67))) * Sz))) * (12.989800) + (floor(((v68 + (-floor(v68))) * Sz))) * (78.233002);
                float v71 = sin(v70);
                float v72 = frac((v71 * 13758.544922)) * Thr + -0.990000;
                float v73 = sin(v69);
                float v74 = frac((v73 * 13758.544922)) * Thr + -0.960000;
                float v75 = saturate(v74 * 24.999987) * -2.000000 + 3.000000;
                float v76 = ((saturate(v74 * 24.999987) * saturate(v74 * 24.999987)) * v75) * ((-v62) + 1.000000) + v62;
                float v77 = ((saturate(v74 * 24.999987) * saturate(v74 * 24.999987)) * v75) * ((-v63) + 1.000000) + v63;
                float v78 = ((saturate(v74 * 24.999987) * saturate(v74 * 24.999987)) * v75) * ((-v64) + 1.000000) + v64;
                float v79 = saturate(v72 * 100.000099) * -2.000000 + 3.000000;
                float v80 = (v79 * (saturate(v72 * 100.000099) * saturate(v72 * 100.000099))) * ((-v76) + 1.000000) + v76;
                float v81 = (v79 * (saturate(v72 * 100.000099) * saturate(v72 * 100.000099))) * ((-v77) + 1.000000) + v77;
                float v82 = (v79 * (saturate(v72 * 100.000099) * saturate(v72 * 100.000099))) * ((-v78) + 1.000000) + v78;
                float v83 = Fade * ((-v13.x) + v80) + v13.x;
                float v84 = Fade * ((-v13.y) + v81) + v13.y;
                float v85 = Fade * ((-v13.z) + v82) + v13.z;
            snow_col = float3(v83, v84, v85);
            }
            col = snow_col;
            break;
        }
        // 6.568：按 asm 整段重写（Atmosphere_Snow_8bits_1.asm）。真值 = 8 层叠加，每层：
        //   q = u0*scale + t*time  →  s = q - round(q)（对称小数，不是 frac）  →  cell = round(s*Size(gp1))
        //   →  h = frac(cos|sin(dot(cell,(12.9898,78.233))) * 13758.544922)
        //   →  w = smoothstep(saturate((h*Threshold(gp0) - thr) * mul))
        //   细节：第 1 层 sin、其余 cos（第 1 层另一路 cos 被 `mul l(0,0,13758,13758)` 咬成 0，等于废弃）；
        //         第 1 层目标色 (0.1,1,1)，其余 (1,1,1)；最终 col = lerp(原色, 叠加结果, Fade(gp3))。
        //   未复刻：真值 vy 翻转读的是全局 cb0[5].y（滤镜参数里没有），此处沿用 gp2<0 近似。
        float vy = (gp2 < 0.0) ? (1.0 - uv_u.y) : uv_u.y;
        float2 u0 = float2(uv_u.x * 2.0 + vy * 2.0 * gp2 * 1.6, vy * 2.0);
        float3 sc = col;
        const float4 L[8] = {
            float4(1.07, 2.14, 0.050, 0.500),
            float4(1.00, 2.00, 0.050, 0.500),
            float4(0.90, 1.80, 0.020, 0.510),
            float4(0.75, 1.50, 0.070, 0.493),
            float4(0.50, 1.00, 0.030, 0.504),
            float4(0.30, 0.60, 0.020, 0.497),
            float4(0.10, 0.20, 0.000, 0.510),
            float4(0.03, 0.06, 0.000, 0.523)
        };
        const float thrs[8] = {0.90, 0.90, 0.90, 0.90, 0.94, 0.95, 0.96, 0.99};
        const float mul_s[8] = {10.0, 10.0, 10.0, 10.0, 16.666666, 19.999996, 24.999987, 100.000099};
        [unroll] for (int li = 0; li < 8; ++li) {
            float4 p = L[li];
            float2 q = u0 * p.xy + gen_time * p.zw;
            float2 cell = floor((q - floor(q)) * gp1);
            float hv = (li == 0) ? sin(dot(cell, float2(12.9898, 78.233)))
                                 : sin(dot(cell, float2(12.9898, 78.233)));
            float h = frac(hv * 13758.544922);
            float m = smoothstep(0.0, 1.0, saturate((h * gp0 - thrs[li]) * mul_s[li]));
            float3 tgt = (li == 0) ? float3(0.1, 1.0, 1.0) : float3(1.0, 1.0, 1.0);
            sc = lerp(sc, tgt, m);
        }
        col = lerp(col, sc, gp3);
        break;
    }
    case 15: { // Oculus_NightVision1
                float lc = max(gp2, 1.0);
                float line_y = floor(uv_u.y * lc) / lc;   // 6.567：真值 `round_ni r1.x, uv.y*lc`，非 floor
                float n = SceneColAt(float2(uv_u.x + gen_time * 9.0, 1.0 - (line_y + gen_time * 7.0))).x;
                float3 s = SceneColAt(float2(uv_u.x + n * 0.01, 1.0 - line_y));
                float lum = dot(s, float3(0.2, 0.5, 0.3));
                float g = n * 0.3 + 0.7;
                float e = (1.0 - lum * g) * 2.0 + 0.5;
                float f = frac(uv_u.y * lc);
                float w = pow(max(1.0 - abs(f * 2.0 - 1.0), 1e-6), e);
                float v = saturate(lum * g * w);
                float4 c_lo = v * float4(0.4, 1.0, 0.2, 2.0) + (1.0 - 2.0 * v) * float4(0.0, 0.1, 0.0, 1.0);
                float4 c_hi = (2.0 * v - 1.0) * float4(0.9, 1.0, 0.6, 1.0) + (2.0 - 2.0 * v) * float4(0.2, 0.5, 0.1, 1.0);
                float4 c4 = (v < 0.5) ? c_lo : c_hi;
                float2 d = abs(uv_u - 0.5) * gp1;
                float vig = 1.0 - d.x * d.x - d.y * d.y;
                col = c4.xyz * vig;
                break;
            }
            case 16: { // Oculus_NightVision2
                float h = frac(sin(dot(uv_u * float2(0.1, 1.0), float2(12.9898, 78.233))) * 43758.546875 + gen_time);
                float nh = 1.0 - (h * 0.5 + 0.5) * 0.5;
                float3 m;
                m.x = dot(col, float3(2.0, -2.0, -2.0)) + (-2.0);
                m.y = dot(col, float3(1.95, 0.04, -1.6)) + 0.1;
                m.z = dot(col, float3(2.0, -2.0, -2.0)) + (-2.0);
                float3 base_c = lerp(col, m * nh, gp0);
                float st = frac(sin(sin(gen_time * 0.23) + gen_time) + uv_u.y * 2.0 + gen_time * 0.25);
                float b0 = (st >= 0.4) ? 1.0 : 0.0;
                float b1 = (st >= 0.6) ? -1.0 : 0.0;
                float bw = (b0 + b1) * (1.0 - (st - 0.4) * (b0 + b1) * 5.0);
                float s_tex = SceneColAt(float2(uv_u.x * 0.5 + 1.0 + gen_time * 8.0, 1.0 - (uv_u.y + 3.0 + cos(gen_time) * gen_time * 16.0))).x;
                base_c += bw * (s_tex * s_tex);
                float scan = sin(uv_u.y * 300.0 + gen_time * 10.0) * 0.1 + 0.9;
                float flicker = cos(gen_time * 110.0) * 0.01 + 0.79;
                float band = (frac(uv_u.y * 30.0 + gen_time) + 12.0) * 0.076923;
                float vig = uv_u.x * uv_u.y * 6.0 * (1.5 - uv_u.x) * (1.5 - uv_u.y) + 0.5;
                col = base_c * band * vig * scan * flicker;
                break;
            }
            case 17: { // Oculus_NightVision3
                float t = gen_time;
                float st = frac(sin(sin(t * 0.23) + t) + uv_u.y * 2.0 + t * 0.25);
                float b0 = (st >= 0.4) ? 1.0 : 0.0;
                float b1 = (st >= 0.6) ? -1.0 : 0.0;
                float bw = (b0 + b1) * (1.0 - (st - 0.4) * (b0 + b1) * 5.0);
                float jit_on = (sin(cos(t * 2.0) * 2.0 + t) >= 0.9) ? 1.0 : 0.0;
                float jx = jit_on * sin(uv_u.y * 20.0 + t) * 0.004 * (cos(t * 80.0) + 1.0);
                float3 s = SceneColAt(float2(uv_u.x + jx, 1.0 - uv_u.y));
                float s_tex = SceneColAt(float2(uv_u.x * 0.5 + 1.0 + t * 8.0, 1.0 - (uv_u.y + 3.0 + cos(t) * t * 16.0))).x;
                float acc = s.x + bw * (s_tex * s_tex);
                float band = (frac(uv_u.y * 30.0 + t) + 12.0) * 0.076923;
                float vig = (uv_u.x * uv_u.y * 6.0 * (1.5 - uv_u.x) * (1.5 - uv_u.y)) * gp0 + 0.5;
                float v = acc * band * vig;
                float scan = sin(uv_u.y * 300.0 + t * 10.0) * 0.1 + 0.9;
                float flk = cos(t * 110.0) * 0.01 + 0.79;
                float3 tint = float3(0.55, gp0 * 0.25 + 1.55, 0.55) * gp0;
                col = float3(v, v, v) * tint * scan * flk;
                break;
            }
            case 18: { // Oculus_NightVision5
                float t = gen_time;
                float st = frac(cos(cos(t * 0.23) + t) + uv_u.y * 2.0 + t * 0.25);
                float b0 = (st >= 0.4) ? 1.0 : 0.0;
                float b1 = (st >= 0.6) ? -1.0 : 0.0;
                float bw = (b0 + b1) * (1.0 - (st - 0.4) * (b0 + b1) * 5.0);
                float s_tex = SceneColAt(float2(uv_u.x * 0.5 + 1.0 + t * 8.0, 1.0 - (uv_u.y + 3.0 + sin(t) * t * 16.0))).x;
                float streak = bw * (s_tex * s_tex) * 0.125;
                float3 m;
                m.x = dot(col, float3(2.0, -2.0, -2.0)) + (-2.0);
                m.y = dot(col, float3(1.95, 0.04, -1.6)) + 0.1;
                m.z = dot(col, float3(2.0, -2.0, -2.0)) + (-2.0);
                m += streak;
                float band = (frac(uv_u.y * 30.0 + t) + 12.0) * 0.076923;
                float vig = uv_u.x * uv_u.y * 6.0 * (1.5 - uv_u.x) * (1.5 - uv_u.y) + 0.5;
                float scan = cos(uv_u.y * 250.0 + t * 10.0) * 0.1 + 0.9;
                float flk = cos(t * 110.0) * 0.01 + 0.79;
                float3 nv = m * band * vig * scan * flk;
                float bx = uv_u.x * 1.388889;
                float s_sm = max(gp2, 1e-6);
                float m1 = 1.0 - smoothstep(0.0, 1.0, saturate((length(float2(-bx - gp3 + 0.694, -uv_u.y + 0.5)) - gp1) / (-s_sm)));
                float m2 = 1.0 - smoothstep(0.0, 1.0, saturate((length(float2(-bx + gp3 + 0.694, -uv_u.y + 0.5)) - gp1) / (-s_sm)));
                nv = nv * (1.0 - m1 * m2);
                col = lerp(col, nv, gp0);
                break;
            }
            case 19: { // Oculus_ThermaVision
                float l = (col.r + col.g + col.b) * 0.333333;
                float tv = max(gp0, 1e-6);
                if (l >= tv) {
                    float f = (l - tv) / tv;
                    col = float3(1.0, 1.0 - f, 0.0);
                } else {
                    float f = l / tv;
                    col = float3(f, 0.0, 1.0 - f);
                }
                break;
            }
            case 20: { // NightVision_4
                float h = frac(cos(dot(uv_u * float2(0.1, 1.0), float2(12.9898, 78.233))) * 43758.546875 + gen_time);
                float nh = 1.0 - (h * 0.5 + 0.5) * 0.5;
                float3 m;
                m.x = dot(col, float3(2.0, -2.0, -2.0)) + (-2.0);
                m.y = dot(col, float3(1.95, 0.04, -1.6)) + 0.1;
                m.z = dot(col, float3(2.0, -2.0, -2.0)) + (-2.0);
                col = lerp(col, m * nh, gp0);
                break;
            }
            case 21: { // NightVisionFX
                float2 d = uv_u - 0.5;
                float r2 = 2.0 * (d.x * d.x) * (d.y * d.y) + 0.83;
                float2 u_dist = lerp(uv_u, (d * 1.2) * r2 + 0.5, gp4);
                // 6.567：噪声时间种子取整是 `round_ni r0.x, cb0[2].x*8`，非 floor。
                float n = frac(sin(dot(u_dist * floor(gen_time * 8.0), float2(12.9898, 78.233))) * 43758.546875) * gp5;
                float3 s = SceneColAt(float2(u_dist.x, 1.0 - u_dist.y)) + n * 0.5;
                float rv = length(0.5 - uv_u);
                float v1 = smoothstep(0.0, 1.0, saturate((rv - (gp2 + 0.15)) * 2.857143));
                float v2 = smoothstep(0.0, 1.0, saturate((rv - (gp2 + 0.25)) * (-4.0)));
                s = s - v1 * gp3 + v2 * gp9 + gp6;
                float scan = (sin(uv_u.y * gp7 * 300.0 + gen_time * 10.0) * 0.1 - 0.2) * gp8 + 1.0;
                float3 tinted = float3(s.r * 0.55, s.g * (gp1 * 0.25 + 1.55), s.b * 0.55) * scan + float3(gp10, gp11, gp12);
                float3 nv = lerp(tinted, s, gp0);
                float bx = uv_u.x * 1.388889;
                float sm_den = (abs(gp14) > 1e-6) ? (-gp14) : -1e-6;
                float m1 = 1.0 - smoothstep(0.0, 1.0, saturate((length(float2(-bx - gp15 + 0.694, -uv_u.y + 0.5)) - gp13) / sm_den));
                float m2 = 1.0 - smoothstep(0.0, 1.0, saturate((length(float2(-bx + gp15 + 0.694, -uv_u.y + 0.5)) - gp13) / sm_den));
                col = nv * (1.0 - m1 * m2);
                break;
            }
            case 22: { // Alien_Vision
                float bt = gp2 * gen_time;
                float f0 = (sin(bt * 6.0) + 1.0) * 0.5 * (sin(bt * 16.0) * 0.5 + 1.0);
                float f3 = f0 * f0 * f0;
                float r = length(uv_u - 0.5);
                float off = r * f3;
                float3 s;
                s.r = SceneColAt(clamp(float2(uv_u.x + off * 0.05, 1.0 - uv_u.y), 0.0, 1.0)).r;
                s.g = col.g;
                s.b = SceneColAt(clamp(float2(uv_u.x - off * 0.05, 1.0 - uv_u.y), 0.0, 1.0)).b;
                s -= sin(uv_u.y * 800.0) * 0.04;
                float vig = 1.0 - r * 0.5;
                float l = (s.r * vig + s.g * vig + s.b * vig) * 0.333333;
                float tv = max(gp0, 1e-6);
                float3 c_top = float3(0.1, sin(gen_time * 4.0) * 0.241546 + 0.5, 0.0);
                float3 c_hi = lerp(float3(0.1, cos(gen_time * 2.0) * 0.241546 + 1.0, 0.1), c_top, (l - tv) / tv);
                float3 c_lo = lerp(float3(0.0, sin(gen_time) * 0.241546 + 0.5, 0.1), c_top, l / tv);
                col = (l >= tv) ? c_hi : c_lo;
                break;
            }
            case 23: { // TV_50
                float2 p = (uv_u - 0.5) * 2.2;
                float2 q;
                q.x = p.x * (1.0 + (abs(p.y) * 0.2) * (abs(p.y) * 0.2));
                q.y = p.y * (1.0 + (abs(q.x) * 0.25) * (abs(q.x) * 0.25));
                float2 u1 = saturate((q * 0.5 + 0.5) * 0.92 + 0.04);
                float w = cos(u1.y * 31.0 + gen_time * 0.33 + 0.3) * cos(u1.y * 21.0 + gen_time * 0.3) * cos(u1.y * 29.0 + gen_time * 0.7);
                float u_off = u1.x + w * 0.0017;
                float2 u_samp = lerp(uv_u, float2(u_off + 0.001, u1.y + 0.001), gp0);
                float3 c0 = SceneColAt(float2(u_samp.x, 1.0 - u_samp.y));
                float3 c1 = SceneColAt(float2(u1.x + (w * 0.0017 + 0.025) * 0.75 + 0.001, 1.0 - (u1.y + 0.001 - 0.015)));
                float3 sc = c0 + 0.05 + c1 * float3(0.08, 0.05, 0.08);
                sc = saturate(sc * 0.6 + sc * sc * 0.4);
                float vig = pow(max(u1.x * u1.y * 16.0 * (1.0 - u1.x) * (1.0 - u1.y), 1e-6), 0.3);
                sc *= vig * float3(3.66, 2.94, 2.66);
                float scan = pow(max(cos(u1.y * 0.3 * 1.5 + gen_time * 3.5) * 0.35 + 0.35, 1e-6), 1.7) * 0.7 + 0.4;
                sc *= scan;
                float lum = dot(sc, float3(0.222, 0.707, 0.071));
                // 6.567：扫描线/噪声单元是 `round_ni`（250 行像素化 + 亮度档位），三处均为 round。
                float rx = floor(u1.x * 250.0);
                float ry = floor(u1.y * 250.0);
                float h = frac(sin(dot(float2(rx, ry) * gen_time * 0.001, float2(12.9898, 78.233))) * 43758.546875) + 0.25;
                float bar = min(floor(cos(u1.y * 6.0 + gen_time * 2.6) + 1.95), 1.0);
                float flk = cos(gen_time * 110.0) * 0.01 + 1.0;
                float g = min(h, 1.1) * min(bar, 1.1);
                float3 tv50 = lum * (h * bar + flk);
                col = lerp(c0, tv50, gp0);
                break;
            }
            case 24: { // TV_Tiles
                float r = length(0.5 - uv_u);
                float m = 1.0 - smoothstep(0.0, 1.0, saturate((r - gp2) / (-max(gp3, 1e-6))));
                float3 acc = 0.0;
                float2 g = uv_u * 256.0 + gen_time;
                float step_s = max(gp0 * 2.0, 1e-4);
                for (int k = 0; k < 6; ++k) {
                    float2 ci = floor(g);
                    float2 cf = frac(g);
                    float s = sin(dot(ci, float2(7.0, 31.0)) + gen_time * 0.01);
                    float4 f4 = frac((s + float4(0.035, 0.01, 0.0, 0.7)) * 13.54517);
                    float w = smoothstep(0.0, 1.0, saturate((f4.w - 0.45) * 9.999998));
                    float e = sqrt(cf.x * cf.y * 16.0 * (1.0 - cf.x) * (1.0 - cf.y));
                    acc = (acc + f4.xyz * w * e) * 0.5;
                    g /= step_s;
                }
                float3 mulc = pow(max(acc * 2.5, 1e-6), float3(1.0, 1.0, 0.7)) * gp1;
                col = lerp(col, col * mulc, m * gp4);
                break;
            }
            case 25: { // TV_Vcr
                float2 p = uv_u - 0.5;
                float r2 = dot(p * p, p.yx * p.yx) + 0.833333;
                float2 uv2 = (p * 1.2) * r2 + 0.5;
                float2 p2 = (p * r2) * 1.2;
                float w1 = (sin(cos(gen_time * 4.0) * 4.0 + gen_time) >= 0.3) ? (sin(uv2.y * 10.0 + gen_time) * 0.02) : 0.0;
                float w2 = cos(gen_time * 80.0) + 1.0;
                float jit = (sin(cos(gen_time * 3.0) * 2.0 + gen_time) >= 0.9) ? 0.4 : 0.0;
                float ux = uv2.x + (w1 * w2) / (1.0 + 20.0 * (uv2.y - frac(gen_time * 0.25)) * w1);
                float vy = frac(uv2.y + jit * (sin(gen_time * 20.0) * sin(gen_time) + sin(gen_time * 200.0) * 0.1 * cos(gen_time) + 0.5));
                float3 c = SceneColAt(float2(ux, 1.0 - vy));
                float vig = (1.0 - p2.x * p2.x * (sin(cos(gen_time * 5.0) * 5.0 + gen_time) * 0.3 + 3.0)) *
                            (1.0 - p2.y * p2.y * (sin(cos(gen_time * 5.0) * 5.0 + gen_time) * 0.3 + 3.0));
                float st = frac(sin(sin(gen_time * 0.63) + gen_time) + uv2.y * 4.0 + gen_time * 0.5);
                float b0 = (st >= 0.5) ? 1.0 : 0.0;
                float b1 = (st >= 0.6) ? -1.0 : 0.0;
                float bw = (b0 + b1) * (1.0 - (st - 0.5) * (b0 + b1) * 9.999998);
                float s1 = SceneColAt(float2(uv2.x * 0.5 + 1.0 + gen_time * 8.0, 1.0 - (uv2.y + 3.0 + cos(gen_time) * gen_time * 16.0))).x;
                float s2 = SceneColAt(float2(uv2.x * 2.0 + gen_time * 8.0, 1.0 - (uv2.y * 2.0 + cos(gen_time) * gen_time * 16.0))).x;
                c = (c + bw * (s1 * s1) + (s2 * s2) * 0.5) * vig;
                float band = (frac(uv2.y * 30.0 + gen_time) + 12.0) * 0.076923;
                col = c * band;
                break;
            }
            case 26: { // TV_Video3D
                // 6.567：体素化网格是 `round_ni r0.xyz, uv*500`（TVVideo3D_1 L26），非 floor。
                float2 q = floor(uv_u * 500.0) * 0.002;
                float3 hit = float3(0.0, 0.0, 0.0);
                for (int k = 0; k < 64; ++k) {
                    float y = q.y - float(k) * 0.002;
                    float2 su = float2(q.x + 0.75, 2.0 * y + 0.375) * 0.4;
                    float h = SceneColAt(float2(su.x, 1.0 - su.y)).x * 0.2;
                    if (q.y < y + h) hit = float3(q.x + 0.75, 2.0 * y + 0.375, h);
                }
                float3 s = SceneColAt(float2(hit.x * 0.4, 1.0 - hit.y * 0.4));
                float hy1 = SceneColAt(float2(hit.x * 0.4, 1.0 - (hit.y + 0.004) * 0.4)).x * 0.2;
                float hy0 = SceneColAt(float2(hit.x * 0.4, 1.0 - (hit.y - 0.004) * 0.4)).x * 0.2;
                float hx1 = SceneColAt(float2((hit.x + 0.004) * 0.4, 1.0 - hit.y * 0.4)).x * 0.2;
                float hx0 = SceneColAt(float2((hit.x - 0.004) * 0.4, 1.0 - hit.y * 0.4)).x * 0.2;
                float3 n = normalize(float3(max(hx1 - hx0, 0.003) * 0.008, max(hy1 - hy0, 0.003) * 0.008, -0.000064));
                float ndotl = dot(n.xz, float2(0.707107, -0.707107));
                float3 lit = s * max(ndotl, 0.2) * (1.0 + pow(ndotl, 6.0));
                float2 dd = q * float2(0.8, 1.0) - float2(0.4, 0.0); // rough vignette
                float d2 = dot(float3(dd, hit.z), float3(dd, hit.z));
                col = lit * (1.0 - d2) + d2 * 0.8;
                break;
            }
            case 27: { // FX_Ascii
                float2 res_i = round(res);
                float2 pix = uv_u * res_i;
                float bs = max(gp1 * 8.0, 1e-4);
                float2 cell = floor(pix / bs) * bs / res_i;   // 6.568：`round_ni r1.xy, pix/(Size*8)`（bs 已含 8），非 floor
                float3 s = SceneColAt(float2(cell.x, 1.0 - cell.y));
                float lum = (s.r + s.b) / max(gp0, 1e-6);
                uint glyph = 65536u;
                if (lum > 0.8) glyph = 11512810u;
                else if (lum > 0.7) glyph = 13199452u;
                else if (lum > 0.6) glyph = 15252014u;
                else if (lum > 0.5) glyph = 23385164u;
                else if (lum > 0.4) glyph = 15255086u;
                else if (lum > 0.3) glyph = 332772u;
                else if (lum > 0.2) glyph = 65600u;
                float2 fp = frac(pix * 0.125) * 2.0 - 1.0;
                float2 gp = floor(fp * float2(4.0, -4.0) + 2.5);   // 6.568：`round_ni r0.xy`（字形格 index），非 floor
                float bit_on = 0.0;
                if (gp.x >= 0.0 && gp.x <= 4.0 && gp.y >= 0.0 && gp.y <= 4.0) {
                    uint sh = uint(gp.x + gp.y * 5.0);
                    if (((glyph >> sh) & 1u) == 1u) bit_on = 1.0;
                }
                col = lerp(s, s * bit_on, gp1);
                break;
            }
            case 28: { // FX_DarkMatter
                float2 q = (uv_u - float2(gp2, gp3)) / max(gp4, 1e-6);
                float acc = 1.0;
                for (int k = 0; k < 10; ++k) {
                    float fk = float(k);
                    float t = gen_time * gp0 + fk;
                    float2 c = float2(cos(t * 1.52) * sin(t), sin(t * 1.52) * cos(t * 1.1));
                    float d = length(q - c);
                    acc = (acc * (exp2(d * -3.770697) * sin(fk * 0.25) + 1.0)) * 0.85;
                }
                float z = acc * gp1 * 0.3;
                float w = z - gp1 * 0.06;
                float3 s = SceneColAt(float2(uv_u.x + w, 1.0 - (uv_u.y + w)));
                col = s - z * gp5;
                break;
            }
            case 29:   // FX_DigitalMatrix
            case 30: { // FX_DigitalMatrixDistortion
                float spd = (gk == 29) ? gp4 : gp2;
                float s1 = 24.0 / max(gp0 * 0.5, 1e-4);
                float2 g1 = uv_u * s1;
                float c1 = cos(ceil(g1.x) * 12.0) * 4000.0;   // 6.568：真值 `round_pi(ceil)` 取格 + `ge/frc|.|/movc` 向零取整的小数（负值留符号）
                float h1c = c1 - trunc(c1);
                float y1 = uv_u.y * s1 + ceil(gen_time * spd * h1c * 5.0);
                float h1 = frac(sin(dot(float2(ceil(g1.x), ceil(y1)), float2(12.0, 7.0))) * 4000.0);
                float2 f1 = frac(float2(g1.x, y1)) * 6.0 - float2(0.5, 0.5);
                float bit1 = (abs(frac(g1.x) * 6.0 - 2.0) <= 1.1 && int(ceil(f1.y)) == 1) ? 1.0 : 0.0;
                float d1 = (h1 > 0.3) ? bit1 : 0.0;
                float s2 = 24.0 / max(gp0, 1e-4);
                float2 g2 = uv_u * s2;
                float c2 = cos(ceil(g2.x) * 12.0) * 4000.0;
                float h2c = c2 - trunc(c2);
                float y2 = uv_u.y * s2 + ceil(gen_time * spd * h2c * 10.0);
                float h2 = frac(sin(dot(float2(ceil(g2.x), ceil(y2)), float2(12.0, 7.0))) * 4000.0);
                float bit2 = (abs(frac(g2.x) * 6.0 - 2.0) <= 1.1 && h2 > 0.4) ? 1.0 : 0.0;
                if (gk == 29) {
                    float a = d1 * 0.5 + bit2;
                    col = col + float3(gp1 * a, gp2 * a, gp3 * bit2);
                } else {
                    float off = (d1 + bit2) * gp1 * 0.007812;
                    col = SceneColAt(float2(uv_u.x, 1.0 - (uv_u.y + off)));
                }
                break;
            }
            case 31: { // FX_Drunk
                float t = gen_time * gp1;
                float4 s1 = sin(t * float4(1.2, 1.8, 1.8, 1.2)) + 1.0;
                float4 pw = s1 * float4(-0.2, 0.2, 0.075, -0.075) + float4(1.25, 0.85, 0.95, 1.1);
                float2 sc = float2(sin(t * 2.0), cos(t * 2.0));
                float4 off = float4(0.0, sc.x, sc.y, 0.0) / max(res.x, 1.0);
                float4 u4 = uv_u.xyxy + off;
                u4 = (u4 >= -u4) ? frac(abs(u4)) : -frac(abs(u4));
                u4 = lerp(uv_u.xyxy, exp2(log2(max(u4, 1e-6)) * pw), gp4);
                float3 c_a = SceneColAt(clamp(float2(u4.x, 1.0 - u4.y), 0.0, 1.0));
                float off_a = u4.x * c_a.r * gp2 * gp5 * 0.5;
                float3 c_b = SceneColAt(clamp(float2(u4.z + off_a, 1.0 - (u4.w + off_a)), 0.0, 1.0));
                float off_tot = off_a + u4.z * c_a.r * c_b.g * gp2 * gp5 * 0.5;
                float2 ut = uv_u + gen_time;
                float4 wy = sin(ut.y * float4(4.0, 8.0, 40.0, 5.0));
                float2 wx = sin(ut.x * float2(10.0, 30.0));
                float dx = (wy.w * 0.05 + wx.x * 0.01 + wx.y * 0.004) * gp5 * gp3;
                float dy = (wy.x * 0.0266 + wy.y * 0.003 + wy.z * 0.0025) * gp5 * gp3;
                float2 u_c = float2(uv_u.x + dx, uv_u.y + dy);
                float3 c_c = SceneColAt(clamp(float2(u_c.x + off_tot, 1.0 - (u_c.y + off_tot)), 0.0, 1.0));
                float3 m = lerp(c_a, c_b, gp7 - 0.2 + s1.w * 0.2);
                m = lerp(m, c_c, 0.6);
                m.gb = lerp(m.gb - gp6, u_c, 0.4);
                col = lerp(c_c, m, gp5);
                break;
            }
            case 32: { // FX_Drunk2
                float x = sin(sin(gen_time) * 0.05);
                float3 acc = col;
                acc += SceneColAt(float2(uv_u.x - x, 1.0 - uv_u.y));
                acc += SceneColAt(float2(uv_u.x, 1.0 - (uv_u.y - x)));
                acc += SceneColAt(float2(uv_u.x + x, 1.0 - uv_u.y));
                acc += SceneColAt(float2(uv_u.x, 1.0 - (uv_u.y + x)));
                col = acc * 0.2;
                break;
            }
            case 33: { // FX_Hexagon
                float ix = floor(uv_u.x * 36.082848);   // 6.567：真值 `round_ni T_r0.zz`
                float rx = uv_u.x - ix * 0.027714;
                float ry = uv_u.y - frac(ix * 0.5) * 0.032;
                float iy = floor(ry * 31.25);           // 6.567：真值 `round_ni T_r0.z`
                float fy = ry - iy * 0.032;
                bool pick1 = (abs(0.5 - fy * 31.249998) * 0.018476) < rx;
                float hx = pick1 ? ix : (ix - 1.0);
                float hy = pick1 ? iy : (iy - frac((ix - 1.0) * 0.5) * 2.0 + ((fy > 0.016) ? 1.0 : 0.0));
                float u_h = hx * 0.027713;
                float v_h = hy * 0.032 + frac(hx * 0.5) * 0.032;
                col = SceneColAt(float2(u_h, 1.0 - v_h));
                break;
            }
            case 34: { // FX_Hexagon_Black
                float2 ppx = uv_u * res;
                float hs = res.x * gp0;
                float2 hsp = float2(hs * 0.009375, hs * 0.010825);
                float2 cell = floor(ppx / float2(hsp.y, hsp.x));   // 6.567：真值 `round_ni T_r2.xyz`，非 floor
                float2 hpos = cell * float2(hsp.y, hsp.x) + float2(hs * 0.010825, hs * 0.00625);
                float2 hd = hpos - ppx;
                float3 hc = SceneColAt(float2(hpos.x / res.x, 1.0 - hpos.y / res.y));
                float hdist = max(abs(hd.x), abs(hd.x) * 0.5 + abs(hd.y) * 0.866025);
                float b0 = hs * 0.00625 - 1.0;
                float t = saturate((hdist * 1.154701 - b0) / max(hs * 0.00625 - b0, 1e-6));
                col = hc * (1.0 - t * t * (3.0 - 2.0 * t));
                break;
            }
            case 35: { // FX_Hypno
                float bt = gen_time * gp0;
                float ang = bt + sin(bt);
                float ca = cos(ang), sa = sin(ang);
                float zm = sin(bt * 3.0) + 2.0;
                float2 p = uv_u * 2.0 - 1.0;
                p = p * p;
                float2 rp = float2(ca * p.x - sa * p.y, ca * p.y + sa * p.x) * zm;
                float3 q = float3(rp.x, rp.y, rp.x);
                float3 qi = floor(q * float3(6.666667, 6.666667, 1.666667));   // 6.567：真值 `round_ni T_r1.xyz`
                float3 rf = q - qi * float3(0.15, 0.15, 0.6);
                float4 s4 = saturate((rf.xxyy - float4(0.02, 0.06, 0.02, 0.06)) * float4(33.333332, 50.0, 33.333332, 50.0));
                float4 sm = s4 * s4 * (3.0 - 2.0 * s4);
                float m = sm.x * (1.0 - sm.y) + sm.z * (1.0 - sm.w);
                float cz = q.y - floor(q.y * 2.0) * 0.5;   // 6.567：真值 `round_ni r1.y, r0.y*2`
                float3 pat = abs(float3(rf.z, cz, 1.0) * m * float3(gp1, gp2, gp3));
                col = col + pat;
                break;
            }
            case 36: { // FX_InverChromiLum
                // 6.530 勘误（真值 inver_ps.asm L27-60 逐指令）：
                //   a = atan2(r, g)  ← asm 的 atan 多项式把 R 当 y、G 当 x（L46-L51 的 movc 象限修正
                //       等价于 atan2(col.r, col.g)）；此前写成 atan2(g, r)，角度本身就错了
                //   an = a*0.636620；G = a*0.127324（乘的是**未缩放角**，此前误用 an）
                //   出通道：asm L57-60  r0.y = 0.5cos+0.5 → o0.x；r0.x = 0.5sin+0.5 → o0.z
                //   （sincos dst0=sin/dst1=cos，见 FishEye tan(r*a)/tan(a) 反证）此前 R/B 颠倒
                float a = atan2(col.r, col.g);
                float l = (col.r + col.g + col.b) * 2.094393;
                float ca = cos(l) * 0.5 + 0.5;
                float sa = sin(l) * 0.5 + 0.5;
                float an = a * 0.636620;
                col = float3(ca * an * 2.0, a * 0.127324, sa * an * 2.0);
                break;
            }
            case 37: { // FX_Plasma
                float4 t4 = sin(gen_time * float4(0.11, 0.15, 0.11, 0.15)) * float4(20.0, 22.0, 20.0, 22.0) + float4(1000.0, 800.0, 1000.0, 800.0);
                float2 s_y = sin(uv_u.y * float2(0.5, 0.25));
                float2 s_x = sin(uv_u.x * float2(5.0, 3.0) + t4.w);
                float2 w2 = sin((s_y + s_x * 0.01) * t4.zw);
                float2 k2 = cos(t4.z * float2(0.01, 0.02));
                float4 r3 = t4.z * float4(0.005, 0.001, 0.001, 0.005) + uv_u.xyxy;
                float2 sc2 = float2(sin(r3.x), cos(r3.y)) * k2;
                float3 s_a = SceneColAt(float2(sc2.x * 5.0, 1.0 - sc2.y * 5.0));
                float3 s_b = SceneColAt(float2(sin(r3.z), 1.0 - cos(r3.w)));
                float4 r5_off = sin(-float4(t4.w * 0.05, t4.z * 0.035, t4.z * 0.1, t4.z * 0.1));
                float4 r4 = uv_u.xyxy + r5_off;
                float r1w = sin(r4.y * 5.0);
                float r1x_s = sin(t4.w * 0.1);
                float c_p = sin((uv_u.x + sin(-t4.w * 0.04)) * (t4.z * s_b.x * 0.09) * r1w + r1x_s);
                float p_g = abs(sin(t4.z * (uv_u.x - 0.5) * sin(uv_u.y + 0.5))) * s_b.x * 0.5;
                float p_b = w2.y * abs(c_p) * s_a.x * 0.5 + p_g;
                float r1z_s = sin(r4.w);
                float r1x2 = sin((s_b.x * (t4.z * 0.1)) * r4.x * r1w + r1x_s);
                float r0x = p_g + (w2.x * s_a.x) * r1x2 * 0.5;
                float r0y = sin((t4.z * r4.z) * r1z_s * 0.2);
                float g_add = (r0y * s_a.x) * 0.1 + r0x;
                float b_add = (abs(r0y) * s_a.x) * 0.1 + p_b;
                col = col + float3(0.0, g_add, b_add);
                break;
            }
            case 38: { // FX_Screens
                // 6.534 命名勘误（ctor_scan_main_6534.md §2）：IL 字段 `color`、SetColor 属性名 **"_color"**
                //   （下划线 + 小写，不是 "_Color"）；我方走 gc0，逻辑不变。
                float tl = max(gp0, 1.0);
                float2 cell = floor(uv_u * tl) / tl;   // 6.567：真值 `round_ni T_r0.zw, uv*tl`
                float fx = uv_u.x * tl - floor(uv_u.x * tl) - 0.5;
                float3 c_cell = SceneColAt(float2(cell.x, 1.0 - cell.y));
                float d = min(dot(float2(fx * fx - gp2, fx * fx - gp3), float2(fx * fx - gp2, fx * fx - gp3)) * 12.0, 1.0);
                float w = 1.0 - d * d;
                float pulse = clamp((1.0 - frac(c_cell.r + c_cell.g + c_cell.b + gen_time * gp1)) * 3.0 - 1.8, 0.1, 2.0);
                col = col + w * pulse * float4(gc0_r, gc0_g, gc0_b, gc0_a).rgb * 1.1;
                break;
            }
            case 39: { // FX_superDot
                float2 pix = uv_u * res;
                float2 cell = floor(pix * 0.125) * 8.0;
                float2 f = pix - cell;
                float3 s = SceneColAt(float2(cell.x / res.x, 1.0 - cell.y / res.y));
                float2 f8 = f * 0.125;
                float2 f2 = f * f8;
                float2 m = (f2 * 0.03125 + (f8 * f8) * (f2 * 0.03125) - (f8 * f2) * 0.0625) * 32.0 + 0.5;
                col = s * m.x * m.y;
                break;
            }
            case 40: { // FX_8bits
                float2 rx = float2(max(gp0, 1.0), max(gp1, 1.0));
                float2 q = (floor(uv_u * rx) + 0.5) / rx;
                float br = (abs(gp2) < 1e-9) ? 0.001 : gp2;
                float3 c = SceneColAt(float2(q.x, 1.0 - q.y)) + br;
                float3 c3 = c * c * c;
                const float3 pal_c[16] = {
                    float3(0.0, 0.0, 0.0),
                    float3(0.62890625, 0.30078125, 0.26171875),
                    float3(0.414062, 0.753906, 0.781250),
                    float3(0.632812, 0.339844, 0.644531),
                    float3(0.359375, 0.675781, 0.371094),
                    float3(0.308594, 0.265625, 0.609375),
                    float3(0.792969, 0.835938, 0.535156),
                    float3(0.636719, 0.406250, 0.226562),
                    float3(0.429688, 0.324219, 0.042969),
                    float3(0.796875, 0.496094, 0.460938),
                    float3(0.386719, 0.386719, 0.386719),
                    float3(0.542969, 0.542969, 0.542969),
                    float3(0.605469, 0.886719, 0.613281),
                    float3(0.539062, 0.496094, 0.800781),
                    float3(0.683594, 0.683594, 0.683594),
                    float3(1.0, 1.0, 1.0)
                };
                float best1 = min(dot(c3, c3), 1000.0);
                float best2 = 1000.0;
                float3 col1 = pal_c[0], col2 = pal_c[0];
                [unroll] for (int pi = 1; pi < 16; ++pi) {
                    float3 p3 = pal_c[pi] * pal_c[pi] * pal_c[pi];
                    float d = dot(c3 - p3, c3 - p3);
                    if (d < best1) { best2 = best1; col2 = col1; best1 = d; col1 = pal_c[pi]; }
                }
                float n = frac(sin(dot(q, float2(8.5, 0.05))) * 10000.0 * (abs(sin(dot(float2(q.y, q.x), float2(6.5, 0.5)))) + 0.1));
                float thr = best2 / max(best1 + best2, 1e-6) + n * 0.75;
                float chk = (q.x + q.y) - floor((q.x + q.y) * 0.5) * 2.0;
                col = (thr < chk) ? col2 : col1;
                break;
            }
            case 41:   // Drawing_CellShading
            case 42: { // Drawing_CellShading2
                float3 sum_c = 0.0, m_bot = 0.0, m_top = 0.0, m_left = 0.0, m_right = 0.0;
                for (int iy = -2; iy <= 2; ++iy) {
                    for (int ix = -2; ix <= 2; ++ix) {
                        float2 su = uv_u + float2(ix, iy) / res;
                        float3 s = SceneColAt(float2(su.x, 1.0 - su.y));
                        if (abs(ix) <= 1 && abs(iy) <= 1) sum_c += s;
                        if (abs(ix) <= 1 && iy <= 0) m_bot += s;
                        if (abs(ix) <= 1 && iy >= 0) m_top += s;
                        if (ix <= 0 && abs(iy) <= 1) m_left += s;
                        if (ix >= 0 && abs(iy) <= 1) m_right += s;
                    }
                }
                float3 ed = (abs(m_top * (1.0 / 9.0) - m_bot * (1.0 / 9.0)) + abs(m_right * (1.0 / 9.0) - m_left * (1.0 / 9.0))) * 0.5;
                float edge_v = length(ed);
                float3 quant = floor(sum_c * 0.777778) / max(gp1, 1e-6);
                if (gk == 42) {
                    float3 blur_c = 0.0;
                    for (int by = -2; by <= 2; ++by) {
                        for (int bx = -2; bx <= 2; ++bx) {
                            float2 bu = uv_u + float2(bx, by) * (2.0 * gp2) / res;
                            blur_c += 0.16 * SceneColAt(float2(bu.x, 1.0 - bu.y));
                        }
                    }
                    quant = lerp(quant, blur_c * 0.5, gp2);
                }
                col = (edge_v > gp0 + 0.05) ? float3(0.0, 0.0, 0.0) : quant;
                break;
            }
            case 43: { // Drawing_Crosshatch
                const float3 luma_w = float3(0.2126, 0.7152, 0.0722);
                float l_tl = dot(SceneColAt(float2(uv_u.x - inv_w, 1.0 - (uv_u.y - inv_h))), luma_w);
                float l_ml = dot(SceneColAt(float2(uv_u.x - inv_w, 1.0 - uv_u.y)), luma_w);
                float l_bl = dot(SceneColAt(float2(uv_u.x - inv_w, 1.0 - (uv_u.y + inv_h))), luma_w);
                float l_tm = dot(SceneColAt(float2(uv_u.x, 1.0 - (uv_u.y - inv_h))), luma_w);
                float l_bm = dot(SceneColAt(float2(uv_u.x, 1.0 - (uv_u.y + inv_h))), luma_w);
                float l_tr = dot(SceneColAt(float2(uv_u.x + inv_w, 1.0 - (uv_u.y - inv_h))), luma_w);
                float l_mr = dot(SceneColAt(float2(uv_u.x + inv_w, 1.0 - uv_u.y)), luma_w);
                float l_br = dot(SceneColAt(float2(uv_u.x + inv_w, 1.0 - (uv_u.y + inv_h))), luma_w);
                float gx = -l_tl - 2.0 * l_ml - l_bl + l_tr + 2.0 * l_mr + l_br;
                float gy = -l_tl - 2.0 * l_tm - l_tr + l_bl + 2.0 * l_bm + l_br;
                float edge = 1.0 - (gx * gx + gy * gy);
                float cmin = min(col.r, min(col.g, col.b));
                float cmax = max(col.r, max(col.g, col.b));
                float3 sat_c = ((cmax - cmin) > 0.1) ? (col / max(cmax, 1e-6)) : float3(1.0, 1.0, 1.0);
                float lum = dot(col, luma_w);
                // 6.566：四档条纹的相位余数是 `v - round(v*0.1)*10`，不是 `v - floor(v*0.1)*10`。
                //   真值 asm（Drawing_Crosshatch_1 L63-66 / 79-83 / 90-93 / 96-99）四处都是
                //   `mul r,0.1` → `round_ni r,r` → `mad r,-r,l(10),v`，余数落在 [-5,5]；
                //   用 floor 余数落在 [0,10)。Width(gp0) 默认 2 时，前者覆盖 ~70% 面积、后者只 ~20% ——
                //   交叉线密度差 3.5 倍，是肉眼级差异（此前一直没对过这支的真值）。
                float2 px = uv_u * res;
                float px_sum = px.x + px.y;
                float px_dif = px.x - px.y;
                float3 outc = float3(1.0, 1.0, 1.0);
                if (lum < 0.8 && (px_sum - floor(px_sum * 0.1) * 10.0) <= gp0) outc = sat_c * 0.8;
                if (lum < 0.6 && (px_dif - floor(px_dif * 0.1) * 10.0) <= gp0) outc = sat_c * 0.6;
                if (lum < 0.3 && ((px_sum - 5.0) - floor((px_sum - 5.0) * 0.1) * 10.0) <= gp0) outc = sat_c * 0.3;
                if (lum < 0.15 && ((px_dif - 5.0) - floor((px_dif - 5.0) * 0.1) * 10.0) <= gp0) outc = float3(0.0, 0.0, 0.0);
                col = outc * edge;
                break;
            }
            case 44: { // Drawing_Curve
                float lum = dot(col.rbg, float3(0.3, 0.3, 0.4));
                float sz = max(gp0, 1e-6);
                float p0 = sz * 0.001953125;
                float s_v = sin(-10.0 * uv_u.y);
                float s_u = sin(10.0 * uv_u.x);
                float s_d = sin((uv_u.x * (-0.7071) - uv_u.y * 0.7071) * 10.0);
                float diag = dot(uv_u, float2(0.7071, -0.7071));
                float w0 = diag + sz * 0.0001953125 - s_d * 0.03;
                float m0 = fmod(w0, p0);
                float res_v = 1.0;
                if (lum < 0.75 && m0 < sz * 0.000390625) res_v = min(abs((sz * 0.000390625 - m0) / (sz * 0.000390625) - 0.5) * (1.0 / 3.0) + (5.0 / 6.0), 1.0);
                float w1 = uv_u.x + sz * 0.000390625 - s_v * 0.03;
                float m1 = fmod(w1, p0);
                if (lum < 0.63 && m1 < sz * 0.00078125) res_v = min(res_v, abs((sz * 0.00078125 - m1) / (sz * 0.00078125) - 0.5) * (5.0 / 3.0) + (1.0 / 6.0));
                float w2 = uv_u.x + sz * 0.0005859375 - s_v * 0.03;
                float m2 = fmod(w2, p0);
                if (lum < 0.51 && m2 < sz * 0.001171875) res_v = min(res_v, abs((sz * 0.001171875 - m2) / (sz * 0.001171875) - 0.5) * 2.0);
                float w3 = uv_u.y + sz * 0.00078125 - s_u * 0.03;
                float m3 = fmod(w3, p0);
                if (lum < 0.39 && m3 < sz * 0.0015625) res_v = min(res_v, abs((sz * 0.0015625 - m3) / (sz * 0.0015625) - 0.5) * 2.5 - 0.25);
                float w4 = uv_u.y + sz * 0.0009765625 - s_u * 0.03;
                float m4 = fmod(w4, p0);
                if (lum < 0.27 && m4 < sz * 0.001953125) res_v = min(res_v, abs((sz * 0.001953125 - m4) / (sz * 0.001953125) - 0.5) * (10.0 / 3.0) - (2.0 / 3.0));
                // 6.531 补档（dcv_01.asm L105-114）：第 6 档 lum<0.15，off=0.001171875、div=0.00234375、k=5.0、b=−1.5
                float w5 = uv_u.x + sz * 0.001171875 - s_v * 0.03;
                float m5 = fmod(w5, p0);
                if (lum < 0.15 && m5 < sz * 0.00234375) res_v = min(res_v, abs((sz * 0.00234375 - m5) / (sz * 0.00234375) - 0.5) * 5.0 - 1.5);
                col = float3(res_v, res_v, res_v);
                break;
            }
            case 45: { // Drawing_EnhancedComics
                float lum = (col.r + col.g + col.b) * 0.333333;
                float t = smoothstep(gp0 + gp5, gp0 + gp6 + 0.1, lum);
                float3 v = (col * 8.88 - float3(1.0, gp4, gp4)) * 8.39 + float3(1.0, gp4, gp4);
                // 6.534 命名确认（ctor_scan_main_6534.md §2）：IL 字段 `Color`、SetColor 属性名 **"Color"**
                //   （无前导下划线）；我方走 gc0，与 IL 一致。
                col = (v.r > gp1 && v.g < gp2 && v.b < gp3) ? float3(gc0_r, gc0_g, gc0_b) : float3(t, t, t);
                break;
            }
            case 46:   // Drawing_Manga
            case 51:   // Drawing_Manga2
            case 53:   // Drawing_Manga4
            case 54: { // Drawing_Manga5
                const float4 w4 = float4(0.30, 0.59, 0.11, 0.25);
                const float e_off = 0.003906;
                float l_tm = dot(float4(SceneColAt(float2(uv_u.x, 1.0 - (uv_u.y + e_off))), 1.0), w4);
                float l_tr = dot(float4(SceneColAt(float2(uv_u.x + e_off, 1.0 - (uv_u.y + e_off))), 1.0), w4);
                float l_ml = dot(float4(SceneColAt(float2(uv_u.x - e_off, 1.0 - uv_u.y)), 1.0), w4);
                float l_tl = dot(float4(SceneColAt(float2(uv_u.x - e_off, 1.0 - (uv_u.y + e_off))), 1.0), w4);
                float l_bl = dot(float4(SceneColAt(float2(uv_u.x - e_off, 1.0 - (uv_u.y - e_off))), 1.0), w4);
                float l_br = dot(float4(SceneColAt(float2(uv_u.x + e_off, 1.0 - (uv_u.y - e_off))), 1.0), w4);
                float gy = 2.0 * l_tm + l_tr + l_tl - l_bl - 2.0 * l_bl - l_br;
                float gx = l_tr + l_br + 2.0 * l_ml - l_tl - 2.0 * l_ml - l_bl;
                float edge = ((gx * gx + gy * gy) > 0.04) ? -1.0 : 0.0;
                float k = (2136.28125 / max(gp0, 1e-4)) * 1.666667;
                float u_p = uv_u.x * 0.707106 + uv_u.y * 0.707106;
                float v_p = uv_u.x * 0.707106 - uv_u.y * 0.707106;
                float d = cos(k * u_p) * ((gk == 54) ? 0.35 : 0.25) + cos(k * v_p) * 0.25 + 0.5;
                if (gk == 46) {
                    float t = smoothstep(0.0, 1.0, saturate((col.r - (gp0 * 0.125 - 0.2)) * 3.333333));
                    float b = (t > 0.3) ? (t + d) : t;
                    col = float3(b + edge * d, b + edge * d, b + edge * d);
                } else if (gk == 51) {
                    float t = smoothstep(0.0, 1.0, saturate((gp0 * 0.125 - 0.2) * (-3.333333)));
                    float3 b = col + t;
                    if (b.x > 0.3) b += d;
                    col = b + edge * d;
                } else if (gk == 53) {
                    float t = smoothstep(0.0, 1.0, saturate((gp0 * 0.125 - 0.2) * (-3.333333)));
                    float3 b = float3(col.r, col.g, col.g) + t;
                    if (b.x > 0.3) b = (col * 2.0 - d) + float3(b.x, b.z, b.z);
                    col = b + 2.0 * edge * d;
                } else {
                    float a0 = gp0 * 0.0625 - 0.2;
                    float a1 = gp0 * 0.125 + 0.1;
                    float t = smoothstep(0.0, 1.0, saturate(-a0 / max(a1 - a0, 1e-6)));
                    float3 b = col + t;
                    if (b.x > 0.4) b = (col * 2.0 - d) + b;
                    col = b + 2.0 * edge * d;
                }
                break;
            }
            case 47: { // Drawing_Manga_Color
                const float4 w4 = float4(0.1125, 0.22125, 0.04125, 0.25);
                float eo = gp0 * 0.001953125;
                float l1 = dot(float4(SceneColAt(float2(uv_u.x + eo, 1.0 - (uv_u.y - eo))), 1.0), w4);
                float l2 = dot(float4(SceneColAt(float2(uv_u.x - eo, 1.0 - (uv_u.y - eo))), 1.0), w4);
                float d_e = l1 * 4.0 - l2 * 4.0;
                float edge = (d_e * d_e > 0.04) ? -1.0 : 0.0;
                float k = (2136.28125 / max(gp0, 1e-4)) * 0.625;
                float u_p = uv_u.x * 0.707106 + uv_u.y * 0.707106;
                float v_p = uv_u.x * 0.707106 - uv_u.y * 0.707106;
                float d = cos(k * u_p) * 0.25 + 0.5 + cos(k * v_p) * 0.25;
                float4 r0 = (edge * d + 2.0 * float4(col.rgb, col.r)) * float4(0.5, 0.5, 0.5, 1.4);
                float q = floor(r0.w) * 0.357143;
                float s_sub = sin((uv_u.x * 480.0 - uv_u.y * 480.0) * q * 3.15);
                float s_add = sin((uv_u.x * 480.0 + uv_u.y * 480.0) * q * 3.15);
                float h = (r0.x < r0.y) ? s_sub : s_add;
                col = r0.xyz - h * 0.125;
                break;
            }
            case 48:   // Drawing_Manga_Flash
            case 49:   // Drawing_Manga_Flash_Color
            case 50: { // Drawing_Manga_FlashWhite
                float2 p = uv_u - float2(gp2, gp3);
                float a = atan2(p.y, p.x);
                float r = length(p);
                // 6.567：射线角度档位与时间档位都是 `round_ni`（MangaFlashWhite_1 L52-56），非 floor。
                float ang_n = floor((a + gp0 * 3.141593) / max(gp0 * 6.283185, 1e-5) * 700.0);
                float spd = max(gp1, 1.0);
                float tf = max(floor(spd * gen_time) / spd, 0.1);
                float h = frac(sin(dot(float2(ang_n * tf * 0.001429, ang_n * tf * 0.001429), float2(12.9898, 78.233002))) * 43758.546875) * 0.7 + 0.3;
                float ray = (h < tf) ? abs(r * 1.414214 - h) : 0.0;
                if (gk == 48) col = col - gp4 * ray;
                else if (gk == 49) col = lerp(col, float3(gc0_r, gc0_g, gc0_b), ray * gp4);
                else col = col + gp4 * ray;
                break;
            }
            case 52: { // Drawing_Manga3
                float k = (2136.28125 / max(gp0, 1e-4)) * 1.666667;
                float u_p = uv_u.x * 0.707106 + uv_u.y * 0.707106;
                float v_p = uv_u.x * 0.707106 - uv_u.y * 0.707106;
                float d = cos(k * v_p) * 0.25 + (cos(k * u_p) * 0.25 + 0.5);
                float t = smoothstep(0.0, 1.0, saturate((gp0 * 0.125 - 0.2) * (-3.333333)));
                float3 b = float3(col.r, col.g, col.g) + t;
                col = (b.x > 0.3) ? ((col - d * 0.5) + float3(b.x, b.z, b.z)) : b;
                break;
            }
            case 55: { // Drawing_NewCellShading
                float r_tl = SceneColAt(float2(uv_u.x - inv_w, 1.0 - (uv_u.y - inv_h))).r;
                float r_ml = SceneColAt(float2(uv_u.x - inv_w, 1.0 - uv_u.y)).r;
                float r_bl = SceneColAt(float2(uv_u.x - inv_w, 1.0 - (uv_u.y + inv_h))).r;
                float r_tm = SceneColAt(float2(uv_u.x, 1.0 - (uv_u.y - inv_h))).r;
                float r_bm = SceneColAt(float2(uv_u.x, 1.0 - (uv_u.y + inv_h))).r;
                float r_tr = SceneColAt(float2(uv_u.x + inv_w, 1.0 - (uv_u.y - inv_h))).r;
                float r_mr = SceneColAt(float2(uv_u.x + inv_w, 1.0 - uv_u.y)).r;
                float r_br = SceneColAt(float2(uv_u.x + inv_w, 1.0 - (uv_u.y + inv_h))).r;
                float gx = -r_tl - 2.0 * r_ml - r_bl + r_tr + 2.0 * r_mr + r_br;
                float gy = -r_tl - 2.0 * r_tm - r_tr + r_bl + 2.0 * r_bm + r_br;
                if (length(float2(gx, gy)) > gp0) col = float3(0.0, 0.0, 0.0);
                break;
            }
            case 56: { // AAA_WaterDrop (gGenTex[0])
                // 6.755：精确三点差分（CameraFilterPackLegacy_AAA_WaterDrop / CameraFilterPack_AAA_WaterDrop）+ Y 坐标通式修正。
                // SRC: CameraFilterPackLegacy_AAA_WaterDrop / CameraFilterPack_AAA_WaterDrop PS asm（高级 _MainTex_ST 实测 (1,1,0,0)）
                float y_u56 = 1.0 - i.uv.y;
                float tx56 = gen_time * gp3;
                float d56 = max(gp0, 1e-4);
                if (gp7 > 0.5) {
                    // Legacy：gp0=Distortion, gp1=SizeX, gp2=SizeY, gp3=Speed
                    float sx = i.uv.x * gp1, sy = y_u56 * gp2;
                    float2 nA = gGenTex[0].Sample(gNoiseSamp, float2(sx * 1.30, 1.0 - (sy * 1.40 + tx56 * 0.125))).xy / d56;
                    float2 nB = gGenTex[0].Sample(gNoiseSamp, float2(sx * 1.15 - 0.10, 1.0 - (sy * 1.10 + tx56 * 0.225))).xy / d56;
                    float2 nC = gGenTex[0].Sample(gNoiseSamp, float2(sx - 0.20, 1.0 - (sy + tx56 * 0.025))).xy / d56;
                    float2 out_uv = float2(i.uv.x, y_u56) - ((nA - nB) - nC) * 0.333333;
                    col = SceneColAt(float2(out_uv.x, 1.0 - out_uv.y));
                    break;
                }
                float sx = i.uv.x * gp1, sy = y_u56 * gp2;
                float2 n1 = gGenTex[0].Sample(gNoiseSamp, float2(sx * 1.15 - 0.10, 1.0 - (sy * 1.10 + tx56 * 0.225))).xy / d56;
                float2 n2 = gGenTex[0].Sample(gNoiseSamp, float2(sx * 1.30, 1.0 - (sy * 1.40 + tx56 * 0.125))).xy / d56;
                float2 n3 = gGenTex[0].Sample(gNoiseSamp, float2(sx - 0.20, 1.0 - (sy + tx56 * 0.025))).xy / d56;
                float2 out_uv2 = float2(i.uv.x, y_u56) - ((n2 - n1) - n3) * 0.333333;
                col = SceneColAt(float2(out_uv2.x, 1.0 - out_uv2.y));
                break;
            }
            case 57: // Drawing_BluePrint (gGenTex[1])
            case 58: // Drawing_Paper (gGenTex[2])
            case 59: // Drawing_Paper2 (gGenTex[3])
            case 60: { // Drawing_Paper3 (gGenTex[4])
                float a = gp3 * gen_time * 10.0;
                float sa, ca;
                sincos(a, sa, ca);
                // 6.756：原版 CameraFilterPack_Drawing_Paper asm `mul r0.y, cos, 0.02; mul r0.x, sin, 0.02; round_ni`（round_ni 对应 round，非 floor）：
                // r0.x=round(sin*0.02)、r0.y=round(cos*0.02)，随后第 37-38 行 r2.x 乘 r0.y(cos 项)、r2.y 乘 r0.x(sin 项)。
                float2 jit_rc = round(float2(sa, ca) * 0.02);
                // 6.756：纸贴图用原版离线 11 级 mip 链（保留 Unity bottom-up 行序，采样 UV 的 v 向上），故纸贴图 UV 直接取向上坐标 uv_u；
                // pap1 采 uv_u，pap2 采 uv_u + off 并由硬件屏幕导数自动选 mip（详见台账 6.756）。
                float4 pap1 = SamplePaperTex(gk, uv_u);
                float2 off = float2(jit_rc.y * 0.083333 + pap1.z * 0.02, jit_rc.x * 0.083333 + pap1.z * 0.02);
                // 差分点 UV（向上坐标系下 uv_u ± (gp0,0) 或 uv_u ± (0,gp0)，均加 off*0.007812）映射到屏幕 i.uv（y 向下）：
                float2 p_off = float2(off.x * 0.007812, -off.y * 0.007812);
                float corr = gp1 * 25.0;
                float3 s0 = SceneColAt(float2(i.uv.x + p_off.x + gp0, i.uv.y + p_off.y));
                float3 s1 = SceneColAt(float2(i.uv.x + p_off.x, i.uv.y + p_off.y - gp0));
                float3 s2 = SceneColAt(float2(i.uv.x + p_off.x - gp0, i.uv.y + p_off.y));
                float3 s3 = SceneColAt(float2(i.uv.x + p_off.x, i.uv.y + p_off.y + gp0));
                float3 d0 = max(1.0 - abs(col - s0), 0.0);
                float3 d1 = max(1.0 - abs(col - s1), 0.0);
                float3 d2 = max(1.0 - abs(col - s2), 0.0);
                float3 d3 = max(1.0 - abs(col - s3), 0.0);
                float w0 = 4.0 * exp(log(max(d0.x * d0.y * d0.z, 1e-12)) * corr);
                float w1 = 4.0 * exp(log(max(d1.x * d1.y * d1.z, 1e-12)) * corr);
                float w2 = 4.0 * exp(log(max(d2.x * d2.y * d2.z, 1e-12)) * corr);
                float w3 = 4.0 * exp(log(max(d3.x * d3.y * d3.z, 1e-12)) * corr);
                float edge = 1.0 - min(w0 * w1 * w2 * w3, 1.0);
                float pap2z = SamplePaperTex(gk, float2(uv_u.x + off.x, uv_u.y + off.y)).z;
                // 6.755 更正：逐行核对原 asm `mad r0.x, r0.y, -r0.x, r0.x`（r0.y=corner, r0.x=K'）结果即 K'*(1-corner)，原混合式正确，予以恢复。
                float corner = (1.0 - pap1.y) * gp4;
                float mask = edge * pap2z * gp2 * 1.5;
                mask = (mask - mask * corner) * gp2;
                float3 bg;
                float3 gc0_c = float3(gc0_r, gc0_g, gc0_b);
                float3 gc1_c = float3(gc1_r, gc1_g, gc1_b);
                if (gk == 57) {
                    bg = lerp(pap1.x * float3(0.175, 0.402, 0.687) + 0.1, gc1_c, gp5);
                } else if (gk == 60) {
                    bg = lerp(pap1.x * float3(0.834, 0.5952, 0.375), gc1_c, gp5);
                } else {
                    bg = lerp(pap1.xxx, gc1_c, gp5);
                }
                float3 res = lerp(bg, gc0_c, mask);

                if (gk == 59) res -= (1.0 - pap1.y) * 0.5;
                if (gk == 60) res -= corner * 0.1;
                col = lerp(col, res, gp6);
                break;
            }
            case 61: // EyesVision_1 (gGenTex[5])
            case 62: { // EyesVision_2 (gGenTex[6])
                float q = trunc(gen_time * gp2);
                float rx = frac(sin(dot(float2(q * 2.0, q * 2.0), float2(12.9898, 78.233))) * 43758.546875);
                float ry = frac(sin(dot(float2(q * 2.0 + 23.0, q * 2.0 + 23.0), float2(12.9898, 78.233))) * 43758.546875);
                float2 euv = (uv_u + float2(rx, ry) * float2(-0.024, 0.016)) * 0.8 + float2(0.075, 0.05);
                float2 w = (1.0 - uv_u) * gp0 + gp1 * gen_time;
                float wx = sin(w.x) * 0.5 + 1.0;
                float wy = cos(w.y) * 0.5 + 1.0;
                euv += float2(sin(wy) + wx, wy + cos(wx)) * 0.02;
                float2 euv_d = float2(euv.x, 1.0 - euv.y);
                float4 eye = (gk == 61) ? gGenTex[5].Sample(gNoiseSamp, euv_d) : gGenTex[6].Sample(gNoiseSamp, euv_d);
                float sh = sin(gen_time * 0.5);
                float th = (2.0 * q) * (1.0 - sh * sh);
                if (gk == 61) {
                    float2 suv = uv_u + eye.xy * 0.125;
                    float3 sc = SceneColAt(float2(suv.x, 1.0 - suv.y));
                    float3 res = eye.rgb + sc + float3(0.08, 0.08, -0.03);
                    float s1 = saturate((1.41421356 * abs(0.5 - suv.y) - th) * -1.666667);
                    float b1 = (1.0 - (3.0 - 2.0 * s1) * s1 * s1) * gp3;
                    col = res * (1.0 - b1);
                } else {
                    float r_eye = length(0.6 - euv * 1.2) - 0.4;
                    float2 suv = uv_u + eye.xy * 0.0625;
                    float3 sc = SceneColAt(float2(suv.x, 1.0 - suv.y));
                    float s1 = saturate((1.41421356 * abs(0.5 - suv.y) - th) * -1.666667);
                    float s2 = saturate(r_eye * 5.0);
                    float b1 = 1.0 - (3.0 - 2.0 * s1) * s1 * s1;
                    float b2 = (3.0 - 2.0 * s2) * s2 * s2 + b1;
                    col = sc * (1.0 - b2 * gp3) - b2 + eye.rgb;
                }
                break;
            }
            case 63: // OldFilm_Cutting1 (gGenTex[7])
            case 64: { // OldFilm_Cutting2 (gGenTex[8])
                float q = trunc(gen_time * 15.0);
                float rx = frac(sin(dot(float2(q, q), float2(12.9898, 78.233))) * 43758.546875);
                float ry = frac(sin(dot(float2(q + 23.0, q + 23.0), float2(12.9898, 78.233))) * 43758.546875);
                float3 sc = SceneColAt(i.uv + float2(rx, ry) * float2(-0.008, 0.004));
                float vig = pow(max(i.uv.x * (1.0 - i.uv.x) * i.uv.y * (1.0 - i.uv.y) * 16.0, 1e-12), 0.4) + (1.0 - gp1);
                if (gk == 63) {
                    float3 neg = sc / max(vig, 1e-4) - sc * vig;
                    float3 c = sc * vig + gp2 * neg;
                    float lum = dot(float3(0.2126, 0.7152, 0.0722), c) * gp0;
                    float3 film = gGenTex[7].Sample(gNoiseSamp, float2(gen_time * gp3 + uv_u.x, 1.0 - (ry * 0.01 + uv_u.y))).rgb * 4.0;
                    col = lum / max(film, 1e-4);
                } else {
                    float3 c = (sc + gp2 * (1.0 - 2.0 * sc)) * vig;
                    float lum = dot(float3(0.2126, 0.7152, 0.0722), c);
                    float3 film = gGenTex[8].Sample(gNoiseSamp, float2(gen_time * gp3 + uv_u.x, 1.0 - (ry * 0.01 + uv_u.y))).rgb;
                    col = film * 2.0 + lum - (2.0 - gp0);
                }
                break;
            }
            case 65: { // TV_BrokenGlass (gGenTex[9])
                float3 b0 = gGenTex[9].Sample(gNoiseSamp, i.uv * 0.5).rgb;
                float3 b1 = gGenTex[9].Sample(gNoiseSamp, i.uv * 0.5 + float2(0.5, 0.0)).rgb;
                float3 b2 = gGenTex[9].Sample(gNoiseSamp, i.uv * 0.5 + float2(0.5, 0.5)).rgb;
                float3 b3 = gGenTex[9].Sample(gNoiseSamp, i.uv * 0.5 + float2(0.0, 0.5)).rgb;
                float3 g = b1 * gp1 + b0 * gp2 + b2 * gp3 + b3 * gp4;
                col = g * gp0 + SceneColAt(float2(i.uv.x + g.x * 0.001953, i.uv.y - g.x * 0.001953));
                break;
            }
            case 66: { // TV_BrokenGlass2 (gGenTex[10])
                // tv_brokenglass2_01.asm: r1.z = 1 - r1.y (Unity bottom-up Y), t0 top-down => sample at (u, 1 - v)
                float2 bg_uv = float2(uv_u.x * 0.5, uv_u.y * 0.5);
                float4 s00 = gGenTex[10].Sample(gNoiseSamp, float2(bg_uv.x,       1.0 - (bg_uv.y)));
                float4 s10 = gGenTex[10].Sample(gNoiseSamp, float2(bg_uv.x + 0.5, 1.0 - (bg_uv.y)));
                float4 s11 = gGenTex[10].Sample(gNoiseSamp, float2(bg_uv.x + 0.5, 1.0 - (bg_uv.y + 0.5)));
                float4 s01 = gGenTex[10].Sample(gNoiseSamp, float2(bg_uv.x,       1.0 - (bg_uv.y + 0.5)));
                float4 s02 = gGenTex[10].Sample(gNoiseSamp, float2(bg_uv.x,       1.0 - (bg_uv.y + 1.0)));
                float4 s12 = gGenTex[10].Sample(gNoiseSamp, float2(bg_uv.x + 0.5, 1.0 - (bg_uv.y + 1.0)));
                float4 s03 = gGenTex[10].Sample(gNoiseSamp, float2(bg_uv.x,       1.0 - (bg_uv.y + 1.5)));
                float4 s13 = gGenTex[10].Sample(gNoiseSamp, float2(bg_uv.x + 0.5, 1.0 - (bg_uv.y + 1.5)));
                float acc = s00.x * gp0 + s10.x * gp1 + s11.x * gp2 + s01.x * gp3
                          + s01.y * gp4 + s11.y * gp5 + s12.y * gp6 + s02.y * gp7
                          + s02.z * gp8 + s12.z * gp9 + s13.z * gp10 + s03.z * gp11;
                col = SceneColAt(float2(i.uv.x + acc * 0.25, i.uv.y + acc * 0.25)) + acc;
                break;
            }
            case 67: { // TV_Horror (gGenTex[11])
                float w = col.r + (col.g * (col.r + col.g + col.b) * 0.333333) / max(col.b, 1e-4);
                float z = floor(sin(gen_time) * 12.0) * 0.0625;   // 6.567：真值 `round_ni`，非 floor
                float4 fx1 = gGenTex[11].Sample(gNoiseSamp, float2(uv_u.x, 1.0 - uv_u.y));
                float2 uv_fx2 = float2(uv_u.x, z) + gp1 * (col.rg - 0.5);
                float4 fx2 = gGenTex[11].Sample(gNoiseSamp, float2(uv_fx2.x, 1.0 - uv_fx2.y));
                float4 res = fx1 * (w * fx2);
                col = lerp(col, res.rgb, gp0);
                break;
            }
            // ---- 6.531：g8 缺失项 4 支（走 gen 通道；真值出处见 temp\audit\impl_spec_twist_flip_water.md）----
            case 68: { // Distortion_Twist（distortion_twist_01.asm:27-47）
                //   C=(CenterX,CenterY)（up 空间）；q=uv−C；d=|q|₂；h=Size/2；
                //   t=(h−d)/h（仅 d<h 带内）；θ=sin(_Distortion)·t²·16；q'=R(θ)·q
                float2 cu = float2(gp1, gp2);
                float2 qu = uv_u - cu;
                float d = length(qu);
                float h = max(gp3 * 0.5, 1e-6);
                float tw = (h - d) / h;
                float ang = sin(gp0) * tw * tw * 16.0;
                float sn = sin(ang), cs = cos(ang);
                float2 qr = float2(cs * qu.x - sn * qu.y, sn * qu.x + cs * qu.y);
                float2 qf = (d < h) ? qr : qu;
                float2 uu = saturate(qf + cu);
                col = SceneColAt(float2(uu.x, 1.0 - uu.y));
                break;
            }
            case 69: { // Distortion_Twist_Square（distortion_twist_square_01.asm:27-48）ℓ₄ 范数
                float2 cu = float2(gp1, gp2);
                float2 qu = uv_u - cu;
                float2 q2 = qu * qu;
                float d = sqrt(dot(q2, q2));
                float h = max(gp3 * 0.5, 1e-6);
                float tw = (h - d) / h;
                float ang = sin(gp0) * tw * tw * 16.0;
                float sn = sin(ang), cs = cos(ang);
                float2 qr = float2(cs * qu.x - sn * qu.y, sn * qu.x + cs * qu.y);
                float2 qf = (d < h) ? qr : qu;
                float2 uu = saturate(qf + cu);
                col = SceneColAt(float2(uu.x, 1.0 - uu.y));
                break;
            }
            case 70: { // FlipScreen（flipscreen.asm:27-30）
                float2 fu = uv_u;
                if (gp0 > 0.5) fu.x = 1.0 - fu.x;
                if (gp1 > 0.5) fu.y = 1.0 - fu.y;
                col = SceneColAt(float2(fu.x, 1.0 - fu.y));
                break;
            }
            case 71: { // Light_Water 旧版（light_water_1.asm:27-58）
                float T = gen_time;
                float A = gp0;
                float D = gp1;
                float S = gp2;
                float2 p = uv_u;
                float qz = (p.x - 1.2) * D - 10.0;
                float qw = (p.y - 1.2) * D - 10.0;
                float ax = -2.0 * T - qz;
                float ay = -2.0 * T - qw;
                float az = -2.0 * T + qw;
                float aw = -2.0 * T + qz;
                float rx = qz + sin(az) + cos(ax) - 2.0 * T;
                float ry = qw + cos(aw) + sin(ay) - 2.0 * T;
                float sx = sin(rx), cy = cos(ry);
                float r2x = qz / (abs(sx) * 100.0 + 1e-6);
                float r2y = qw / (abs(cy) * 100.0 + 1e-6);
                float z = sqrt(r2x * r2x + r2y * r2y);
                z = 1.2 / max(z, 1e-6) + 0.2;
                z = z * S * 0.666667;
                z = 1.5 - sqrt(max(z, 0.0));
                float r1x = z * z;
                float zoff = r1x * A * 0.285714;
                float3 tx1 = SceneColAt(float2(p.x + zoff, 1.0 - p.y));
                col = tx1 + A * float3(r1x, r1x + 0.3, r1x + 0.5);
                break;
            }
            case 72: { // ADOFAI/PolarScreen（globalgamemanagers.assets path_id=8）
                float2 d = uv_u - 0.5;
                float r = length(d);
                float a = (abs(d.x) + abs(d.y) > 1e-6) ? atan2(d.y, d.x) : 0.0;
                float u_out = frac(r + 0.4);
                float v_out = frac(a * 0.15915494 + 0.5);
                col = SceneColAt(float2(u_out, 1.0 - v_out));
                break;
            }
            case 73: { // Color_Adjust_Levels
                float denom = gp2 - gp0;
                float3 v = (abs(denom) > 1e-6) ? min(max(col - gp0, 0.0) / denom, 1.0) : float3(0.0, 0.0, 0.0);
                float inv_mid = (abs(gp1) > 1e-6) ? (1.0 / gp1) : 1.0;
                v = float3(
                    v.r > 0.0 ? exp2(log2(v.r) * inv_mid) : 0.0,
                    v.g > 0.0 ? exp2(log2(v.g) * inv_mid) : 0.0,
                    v.b > 0.0 ? exp2(log2(v.b) * inv_mid) : 0.0);
                col = v * (gp4 - gp3) + gp3;
                break;
            }
            case 74: { // Color_Chromatic_Plus
                float3 cR = SceneColAt(float2(uv_u.x + gp2, 1.0 - uv_u.y));
                float3 cB = SceneColAt(float2(uv_u.x, 1.0 - (uv_u.y + gp2)));
                float3 cG = col;
                float dist = length(0.5 - uv_u);
                float t = saturate((dist - gp0) / (-gp1));
                float s = 1.0 - (3.0 - 2.0 * t) * t * t;
                col = lerp(cG, float3(cR.r, cG.g, cB.b), s);
                break;
            }
            case 75: { // Convert_Normal
                float iv = gp1;
                float3 c_px = SceneColAt(float2(uv_u.x + iv, 1.0 - uv_u.y));
                float3 c_py = SceneColAt(float2(uv_u.x, 1.0 - (uv_u.y + iv)));
                float3 c_mx = SceneColAt(float2(uv_u.x - iv, 1.0 - uv_u.y));
                float3 c_my = SceneColAt(float2(uv_u.x, 1.0 - (uv_u.y - iv)));
                float h_px = (c_px.r + c_px.g + c_px.b) * gp0 * (1.0 / 3.0);
                float h_mx = (c_mx.r + c_mx.g + c_mx.b) * gp0 * (1.0 / 3.0);
                float h_py = (c_py.r + c_py.g + c_py.b) * gp0 * (1.0 / 3.0);
                float h_my = (c_my.r + c_my.g + c_my.b) * gp0 * (1.0 / 3.0);
                float3 n = normalize(float3((h_mx - h_px) / (2.0 * iv), (h_my - h_py) / (2.0 * iv), 1.0));
                col = n * 0.5 + 0.5;
                break;
            }
            case 76: { // Distortion_ShockWaveManual
                float d = length(uv_u - float2(gp0, gp1));
                float k = saturate((1.0 - exp2(log2(max(abs((d - gp2) * 10.0), 1e-9)) * 0.8)) * gp3 * 0.02);
                float2 uv2 = uv_u - k;
                col = SceneColAt(float2(uv2.x, 1.0 - uv2.y)) + k;
                break;
            }
            case 77: { // TV_MovieNoise
                float t = floor(gen_time * 25.0);
                float n = frac(sin(dot(uv_u * t, float2(12.9898, 78.233002))) * 43758.546875);
                col = col - n * gp0 * 0.3;
                break;
            }
            case 78: { // Broken_Simple
                float2 pos = float2(gp2, gp3);
                float2 d = uv_u - pos;
                float m = (abs(d.x) > 1e-7) ? fmod(d.x + d.y, d.x * 0.5) : 0.0;
                float sc = gp0 - m * gp1;
                float2 uv2 = d * sc + pos;
                col = SceneColAt(float2(uv2.x, 1.0 - uv2.y));
                break;
            }
            case 79: { // Broken_Spliter
                float2 pos = float2(gp0, gp1);
                float2 uv2 = abs(uv_u - pos) + pos;
                col = SceneColAt(float2(uv2.x, 1.0 - uv2.y));
                break;
            }
            case 80: { // FX_Psycho
                float3 c = frac(col + gen_time * 0.5);
                c = floor(c * 8.0) * gp0;
                col = c - floor(c * 0.5) * 2.0;
                break;
            }
            case 81: { // Glitch_Mozaic
                float b = max(gp0 * 0.04, 1e-6);
                float2 cell = floor(uv_u / b + 0.5) * b;
                float3 s = SceneColAt(float2(cell.x, 1.0 - cell.y));
                float k = exp2(log2(max(1.0 - (s.r + s.g + s.b) * (1.0 / 3.0), 1e-9)) * gp0);
                float b2 = max(b * k, 1e-6);
                float2 cell2 = floor(uv_u / b2 + 0.5) * b2;
                float2 uv2 = (cell - cell2) * k + uv_u;
                col = SceneColAt(float2(uv2.x, 1.0 - uv2.y));
                break;
            }
            case 82: { // Blur_Regular
                int lv = max(1, (int)gp0);
                float lvf = round(gp0);
                float2 step_tot = float2(gp1, gp2) / res;
                float2 p0 = uv_u - step_tot * 0.5;
                float2 d = step_tot / max(lvf - 1.0, 1.0);
                float3 acc = SceneColAt(float2(p0.x, 1.0 - p0.y));
                for (int k = 1; k < lv; ++k) {
                    p0 += d;
                    acc += SceneColAt(float2(p0.x, 1.0 - p0.y));
                }
                col = acc / max(lvf, 1.0);
                break;
            }
            case 83:   // Light_Rainbow
            case 84: { // Light_Rainbow2
                float2 p = uv_u - 0.5;
                float w = sin((p.y * gp0) * p.x * 11.1 + gen_time);
                float2 q = float2(p.x, p.y * gp0) + w * 0.15;
                float h = q.x * 0.1 + gen_time * 0.25;
                float3 t = h * 6.0 + float3(0.0, 4.0, 2.0);
                float3 rgb = saturate(abs(t - floor(t * (1.0 / 6.0)) * 6.0 - 3.0) - 1.0);
                float fade = saturate((0.7 - abs(q.y)) * 3.0);
                float band = 1.0 - sin(q.y * q.y * 30.0) * 0.26;
                float3 rb = rgb * fade * band;
                col = (gk == 83) ? (rb + col * 0.5) : (col * rb * 0.5);
                break;
            }
            case 85: { // Pixelisation_Dot
                float sz = max(gp0, 1e-6);
                float2 idx = floor(uv_u / sz);
                float2 cell = idx * sz;
                float2 f = abs((uv_u - cell) / sz - 0.5);
                float3 s = SceneColAt(float2(cell.x, 1.0 - cell.y));
                float3 d3 = s - float3(0.0, 1.0, 0.0);
                float d2 = dot(d3, d3);
                float d8 = d2 * d2 * d2 * d2;
                float t = min(d8 * (2.0 / 3.0), 1.0);
                t = t * t * (3.0 - 2.0 * t);
                float3 c1 = lerp(float3(gp1, gp1, gp1), s, t);
                float lum = dot(c1, float3(0.2126, 0.7152, 0.0722));
                float l2 = lum * lum;
                float lhs = exp2(log2(max(f.x, 1e-9)) * (l2 * 16.0)) + exp2(log2(max(f.y, 1e-9)) * (l2 * 16.0));
                float rhs = exp2(-l2 * 16.0);
                col = (lhs < rhs) ? c1 : float3(gp1, gp1, gp1);
                break;
            }
            case 86: { // TV_Vintage
                float2 p = uv_u - 0.5;
                float s1 = sin(gen_time * 0.1) * 0.1 + 0.9;
                float s2 = sin(gen_time * 110.0) * 0.01 + 0.99;
                float2 uv0 = p * s1 + 0.5;
                float3 cG = SceneColAt(float2(uv0.x, 1.0 - uv0.y));
                float3 cR = SceneColAt(float2(uv0.x + gp0 * 0.003, 1.0 - uv0.y));
                float3 cB = SceneColAt(float2(uv0.x - gp0 * 0.003, 1.0 - uv0.y));
                float3 c3 = float3(cR.r, cG.g, cB.b);
                float3 q = saturate(c3 * (c3 * 0.5) * 1.2 + c3 * 0.5);
                float vig = (1.0 - uv0.x) * (uv0.x * uv0.y * 8.0) * (1.0 - uv0.y) + 0.5;
                float scan = sin(uv0.y * 1000.0 + gen_time * 10.0) * 0.1 + 0.9;
                col = q * vig * float3(0.95, 1.05, 0.95) * scan * s2;
                break;
            }
            case 87: { // Distortion_Noise
                float2 p10 = uv_u * 10.0;
                float4 i0 = floor(float4(p10.x, p10.x, p10.y, p10.y));
                float4 a = i0 + float4(0.0, 1.0, 0.0, 1.0);
                float2 f = p10 - i0.yw;
                float4 b = a.xyxy * (a.xyxy * 34.0 + 1.0);
                b = b - floor(b * (1.0 / 289.0)) * 289.0;
                b = a.zzww + b;
                b = b * (b * 34.0 + 1.0);
                b = b - floor(b * (1.0 / 289.0)) * 289.0;
                float4 p1 = b * (b * 34.0 + 1.0);
                p1 = frac((p1 - floor(p1 * (1.0 / 289.0)) * 289.0) * (1.0 / 41.0));
                float4 b1 = b + 1.0;
                float4 p2 = b1 * (b1 * 34.0 + 1.0);
                p2 = frac((p2 - floor(p2 * (1.0 / 289.0)) * 289.0) * (1.0 / 41.0));
                float2 u = f * f * (3.0 - 2.0 * f);
                float nx = lerp(lerp(p1.x, p1.y, u.x), lerp(p1.z, p1.w, u.x), u.y);
                float ny = lerp(lerp(p2.x, p2.y, u.x), lerp(p2.z, p2.w, u.x), u.y);
                float2 uv2 = uv_u + float2(nx, ny) * gp0 * 0.1;
                col = SceneColAt(float2(uv2.x, 1.0 - uv2.y));
                break;
            }
            case 88: { // Gradients_Rainbow
                float lum = dot(col, float3(0.2126, 0.7152, 0.0722));
                float t = gp0 * (1.0 - 2.0 * lum) + lum;
                float a = abs(t - 0.65) * 3.0;
                float b = abs(t - 0.04) * 5.0;
                float s = saturate((t - 0.04) * 2.439024);
                s = s * s * (3.0 - 2.0 * s);
                float r2z = 1.0 - exp2(log2(max(a, 1e-9)) * 1.5);
                float r2y = (t < 0.5) ? s : r2z;
                float r2x = max(0.15 - b * b, r2z);
                col = lerp(col, saturate(float3(r2x, r2y, r2z)), gp1);
                break;
            }
            case 89: { // TV_VHS_Rewind
                float sx = sin(gen_time * 0.2) * 0.1 + 0.9;
                float rx = abs(sx * (uv_u.x - 0.5)) * gp0;
                float3 r1 = clamp(uv_u.y * gp0 - frac(float3(gp2, gp1, gp1) * (-gen_time)) - 0.05, 0.0, 0.1);
                float rw = (r1.y * 10.0 - 0.5) * (-4.0) + 2.0;
                r1 *= float3(10.0, 10.0, 100.0);
                float rz = rw * sin(r1.z) * 0.02;
                float2 uvc = uv_u + float2(rz, 0.0);
                float ux_p = uvc.x + rx * 0.019;
                float ux_m = uvc.x - rx * 0.019;
                float3 c_m = SceneColAt(float2(ux_m, 1.0 - uvc.y));
                float3 c_p = SceneColAt(float2(ux_p, 1.0 - uvc.y));
                float3 c_c = SceneColAt(float2(uvc.x, 1.0 - uvc.y));
                float3 c3 = float3(c_p.r, c_c.g, c_m.b);
                float w0 = 1.0 - uvc.y;
                float ax = w0 * r1.x;
                float az = w0 * r1.y;
                float3 q = lerp(c3, c3.rrr, ax);
                col = lerp(q, q.rrr, az);
                break;
            }
            case 90: { // TV_ARCADE_3
                float2 d = (uv_u - 0.5) * 2.2;
                float r1y = d.x * (1.0 + (abs(d.y) * 0.18) * (abs(d.y) * 0.18));
                float r1z = d.y * (1.0 + (abs(r1y) * 0.25) * (abs(r1y) * 0.25));
                float2 q = float2(r1y, r1z) * 0.5 + 0.5;
                float uy = q.y * 0.92 + 0.04;
                float ux = q.x * 0.92 + 0.04;
                float uz = q.y * 0.92 + 0.041;
                float s1 = sin(uy * 21.0 + gen_time * 0.3) * sin(uy * 29.0 + gen_time * 0.7);
                float s2 = sin(uy * 31.0 + gen_time * 0.3 + 0.3);
                float u_samp = ux + s1 * s2 * 0.0017 + 0.001;
                float3 s = SceneColAt(float2(u_samp, 1.0 - uz)) + 0.05;
                s = saturate(s * 0.6 + s * s * 0.4);
                float vig = exp2(log2(max(16.0 * ux * uy * (1.0 - ux) * (1.0 - uy), 1e-9)) * 0.3);
                s *= vig * float3(2.66, 2.94, 2.66);
                float sc = exp2(log2(max(sin(uy * res.y * 1.5 + gen_time * 3.5) * 0.35 + 0.35, 1e-9)) * 1.7);
                s *= (sc * gp2 * 0.7 + 0.4) * 1.01;
                bool oob = (ux < 0.0 || uy < 0.0 || ux > 1.0 || uy > 1.0);
                col = oob ? float3(0.0, 0.0, 0.0) : s;
                break;
            }
            case 91: { // Vision_Rainbow
                float2 d = uv_u - float2(gp1, gp2);
                float a = (abs(d.x) + abs(d.y) > 1e-6) ? atan2(d.y, d.x) : 0.0;
                float h = gp3 * a + (gen_time * gp0 + 20.0);
                float3 t = h * 6.0 + float3(0.0, 4.0, 2.0);
                float3 f = saturate(abs(fmod(t, 6.0) - 3.0) - 1.0);
                float3 rb = f * f * (3.0 - 2.0 * f);
                float dist = length(float2(gp1, gp2) - uv_u);
                float m = saturate((dist - gp4) * (-2.857143));
                float sm = 1.0 - (3.0 - 2.0 * m) * m * m;
                col = lerp(col, rb, sm);
                break;
            }
            case 92: { // Vision_Psycho
                float3 r1 = float3(uv_u, 1.0) - 0.5;
                float3 s01 = SceneColAt(float2(0.1, 0.5));
                float3 r2 = (s01 * 0.01 + r1) * 0.5;
                float ct = cos(gen_time);
                float3 r4 = r1;
                float3 r5 = float3(0.0, 0.0, 0.0);
                float r6x = 0.0;
                for (int w = 0; w < 12; ++w) {
                    float3 r8 = r4 + ct;
                    float r1w = r6x;
                    for (int k = 0; k < 10; ++k) {
                        r8 = abs(r8.zyx - 0.2) - 0.7;
                        r1w += exp2(abs(dot(r8, r4)) * (-2.885390));
                    }
                    r6x = r1w * 0.333333;
                    float r6y = r1w * 0.033333;
                    r4 += r2 * r6x;
                    float p2 = r6x * r6x;
                    float p3 = r6x * p2;
                    r5 = r5 * 0.97 + float3(p3 * gp2, p2 * gp3, gp3) * r6y;
                }
                float r0z = -0.05 - gp1;
                float r0w = length(0.5 - uv_u);
                float t = saturate((r0w - gp0) / r0z);
                float sm = 1.0 - (3.0 - 2.0 * t) * t * t;
                float3 lg = log2(max(r5 + 1.0, 1e-9));
                float2 uv2 = uv_u * (lg.r * 0.138629);
                float3 c2 = SceneColAt(float2(uv2.x, 1.0 - uv2.y)) + lg * 0.277259;
                col = lerp(col, c2, sm);
                break;
            }
            case 93: { // Blur_Bloom
                float2 step = gp0 / res;
                float w[3] = { 1.0, 2.0, 1.0 };
                float3 acc = float3(0.0, 0.0, 0.0);
                for (int i = 0; i < 3; ++i) {
                    for (int j = 0; j < 3; ++j) {
                        float2 uv2 = uv_u + float2((float)(i - 1) * step.x, (float)(j - 1) * step.y);
                        acc += SceneColAt(float2(uv2.x, 1.0 - uv2.y)) * (w[i] * w[j]);
                    }
                }
                col = lerp(col, acc * 0.125, gp1);
                break;
            }
            case 94: { // Blur_DitherOffset
                int lv = max(1, (int)gp0);
                float lvf = round(gp0);
                float2 step_tot = float2(gp1, gp2) / res;
                float n = frac(sin(dot(uv_u + frac(gen_time), float2(12.9898, 78.233002))) * 43758.546875);
                float2 d = step_tot / max(lvf - 1.0, 1.0);
                float2 p0 = uv_u - step_tot * 0.5 + ((n <= 0.5) ? 0.5 : 0.0) * d;
                float3 acc = SceneColAt(float2(p0.x, 1.0 - p0.y));
                for (int k = 1; k < lv; ++k) {
                    p0 += d;
                    acc += SceneColAt(float2(p0.x, 1.0 - p0.y));
                }
                col = acc / max(lvf, 1.0);
                break;
            }
            case 95: { // Blur_Steam
                float step_q = (gp1 == 1.0) ? 0.01 : max(1.0 - gp1, 0.01);
                float3 acc = float3(0.0, 0.0, 0.0);
                for (float r = 0.0; r < 1.0; r += step_q) {
                    float rad = r * gp0;
                    for (float a = 0.0; a < 1.0; a += step_q) {
                        float ang = a * 6.283184;
                        float2 uv2 = uv_u + float2(cos(ang), sin(ang)) * rad;
                        acc += SceneColAt(float2(uv2.x, 1.0 - uv2.y));
                    }
                }
                col = acc * (step_q * step_q);
                break;
            }
            case 96: { // TV_ARCADE_2
                float2 d = (uv_u - 0.5) * 2.2;
                float r1x = d.x * (1.0 + (abs(d.y) * 0.2) * (abs(d.y) * 0.2));
                float r1y = d.y * (1.0 + (abs(r1x) * 0.25) * (abs(r1x) * 0.25));
                float2 q = (float2(r1x, r1y) * 0.5 + 0.5) * 0.92 + 0.04;
                float2 uvc = saturate(uv_u + gp3 * (q - uv_u));
                float s1 = sin(uvc.y * 21.0 + gen_time * 0.3) * sin(uvc.y * 29.0 + gen_time * 0.7);
                float s2 = sin(uvc.y * 31.0 + gen_time * 0.3 + 0.3);
                float jit = s1 * s2;
                float u_a = uvc.x + jit * 0.0017 + 0.001;
                float3 c2 = SceneColAt(float2(u_a, 1.0 - (uvc.y + 0.001))) + 0.05;
                float w = clamp(uvc.y * gp0 - frac(-gp1 * gen_time) - 0.05, 0.0, 0.1);
                float w1 = (1.0 - pow(w * 10.0 - 0.5, 2.0) * 4.0) * sin(w * 100.0) * 0.02;
                float2 uvd = uvc + float2(w1, 0.0);
                float u_b = uvd.x + (jit * 0.0017 + 0.025) * 0.75 + 0.001;
                float3 c1 = SceneColAt(float2(u_b, 1.0 - (uvd.y - 0.015 + 0.001)));
                float3 s = c2 + c1 * float3(0.08, 0.05, 0.08);
                s = saturate(s * 0.6 + s * s * 0.4);
                float vig = exp2(log2(max(16.0 * uvd.x * uvd.y * (1.0 - uvd.x) * (1.0 - uvd.y), 1e-9)) * 0.3);
                s *= vig * float3(2.66, 2.94, 2.66);
                float sc = exp2(log2(max(sin(uvd.y * res.y * 1.5 + gen_time * 3.5) * 0.35 + 0.35, 1e-9)) * 1.7);
                s *= (sc * gp2 * 0.7 + 0.4) * (1.0 + sin(gen_time * 110.0) * 0.01);
                float3 base = SceneColAt(float2(uvd.x, 1.0 - uvd.y));
                col = lerp(base, s, gp3);
                break;
            }
            case 97: { // VHS_Tracking
                float r0x = frac(sin(dot(float2(gen_time, gen_time), float2(12.98, 78.129997))) * 43858.554688);
                float r0y = sin(r0x) * 0.1;
                float rx = r0x * abs(cos(gen_time)) * 100.0;
                float ry = exp2(-pow(uv_u.y * 32.0 - rx, 2.0) * 0.060112);
                float rz = uv_u.x - r0y * ry;
                float r2x = -r0y * ry;
                float row = floor(rz * 10.0);
                float off = rz * 100.0 - row * 10.0;
                float r1x = sin(gen_time) * off;
                float r0y2 = frac(sin(dot(float2(off, off), float2(12.98, 78.129997))) * 43858.554688);
                float r1y2 = sin(cos(rx * 0.5) * 36.0);
                bool band_noise = (0.4 < r0y2) || (r1y2 < r1x);
                float bt = floor(gen_time * 0.6);
                float r1z = frac(sin(dot(float2(bt, bt), float2(12.98, 78.129997))) * 43858.554688) * gp0;
                float r1x2 = frac(sin(dot(float2(r1z, gen_time), float2(12.98, 78.129997))) * 43858.554688);
                float y0 = cos(rx * 0.5);
                float y1 = y0 + r1x2 * 0.25;
                bool in_band = band_noise && (y0 < uv_u.y) && (uv_u.y < y1);
                float2 uv2 = uv_u + gp0 * float2(r2x, 0.0);
                col = SceneColAt(float2(uv2.x, 1.0 - uv2.y)) + (in_band ? 1.0 : 0.0);
                break;
            }
            case 98: { // Pixelisation_OilPaintHQ
                float2 step = gp0 / res;
                float3 m0 = float3(0.0, 0.0, 0.0), s0 = float3(0.0, 0.0, 0.0);
                float3 m1 = float3(0.0, 0.0, 0.0), s1 = float3(0.0, 0.0, 0.0);
                for (int j = 0; j <= 4; ++j) {
                    for (int ii = 0; ii <= 4; ++ii) {
                        float2 uv0 = uv_u + float2((float)ii, (float)j) * step;
                        float3 c0 = SceneColAt(float2(uv0.x, 1.0 - uv0.y));
                        m0 += c0; s0 += c0 * c0;
                        float2 uv1 = uv_u + float2((float)(ii - 4), (float)(j - 4)) * step;
                        float3 c1 = SceneColAt(float2(uv1.x, 1.0 - uv1.y));
                        m1 += c1; s1 += c1 * c1;
                    }
                }
                m0 *= 0.04; m1 *= 0.04;
                float3 d0 = abs(s0 * 0.04 - m0 * m0);
                float3 d1 = abs(s1 * 0.04 - m1 * m1);
                float v0 = d0.r + d0.g + d0.b;
                float v1 = d1.r + d1.g + d1.b;
                float3 base0 = (v0 < 100.0) ? m0 : float3(0.0, 0.0, 0.0);
                col = (v1 < min(v0, 100.0)) ? m1 : base0;
                break;
            }
            case 99: { // FX_Glitch3
                float t_q = floor(gen_time * 4.0) * 37.5;
                float band = floor(uv_u.y * 16.0);
                float h0 = frac(sin(dot(float2(band * 0.0625 + t_q, band * 0.0625 + t_q), float2(12.9898, 78.233002))) * 43758.546875) * 16.0;
                float q0 = floor(h0 * gen_time) / max(h0, 1e-6) * 5.0 + uv_u.y;
                float b1 = floor(q0 * 11.0) * 0.090909;
                float b2 = floor(q0 * 7.0) * 0.142857;
                float r1x = frac(sin(dot(float2(b1, b1), float2(12.9898, 78.233002))) * 43758.546875);
                float r0x = frac(sin(dot(float2(b2, b2), float2(12.9898, 78.233002))) * 43758.546875) * 1.5;
                float rv = (r1x * 0.5 + r0x) * 2.0 - 1.0;
                float sg = (0.0 < rv ? 1.0 : 0.0) - (rv < 0.0 ? 1.0 : 0.0);
                float mag = saturate((abs(rv) - 0.6) * 2.5) * sg;
                float r1x_div = saturate(10.5 - gp0 * mag);
                float r1y = mag * gp0;
                float r0x_clamp = saturate(gp0 * mag - 0.5);
                float denom_y = 1.0 - abs(r1y) * 3.0 * r1x_div;
                float2 uv2 = saturate(uv_u + float2(r1y * 0.1, 0.0));
                float n = frac(sin(dot(uv_u * (gen_time * 100.0), float2(12.9898, 78.233002))) * 43758.546875) * 0.5;
                float3 s = SceneColAt(float2(uv2.x, 1.0 - uv2.y));
                float y0 = dot(s, float3(-0.299, 0.587, 0.114));
                float u0 = dot(s, float3(-0.14713, -0.28886, 0.436)) / denom_y;
                float v0 = dot(s, float3(0.615, -0.51499, -0.10001)) + r1y * 1.125 * r0x_clamp;
                float3 yuv_c = float3(y0 + v0 * 1.13983, y0 + dot(float2(-0.39465, -0.58060), float2(u0, v0)), y0 + u0 * 2.03211);
                float3 mixed = lerp(yuv_c, float3(0.0, 0.0, 0.0), n);
                col = lerp(s, mixed * 2.0, gp1);
                break;
            }
            case 100: { // TV_Old_Movie
                float t_s = round(gen_time * 15.0);
                float h1 = frac(sin(dot(float2(t_s, 1.0), float2(12.9898, 78.233002))) * 43758.546875);
                float h2 = frac(sin(dot(float2(t_s + 23.0, t_s + 8.0), float2(12.9898, 78.233002))) * 43758.546875);
                float2 uvs = uv_u + float2(h1, h2) * 0.002;
                float3 s = SceneColAt(float2(uvs.x, 1.0 - uvs.y));
                float lum = dot(float3(0.2126, 0.7152, 0.0722), s);
                float rw = frac(sin(dot(float2(1.0, 1.0), float2(12.9898, 78.233002))) * 43758.546875);
                float v1 = uv_u.x * (1.0 - uv_u.x) * uv_u.y * (1.0 - uv_u.y) * 16.0;
                float r1w = v1 * ((rw + 0.5) * 0.3 + 0.7) + (rw * 0.4) + 1.0;
                float vig = exp2(log2(max(v1, 1e-9)) * 0.4) * r1w;
                int n_scr = (int)(rw * 8.0);
                for (int si = 0; si < 2; ++si) {
                    if (si < n_scr) {
                        float sh = frac(sin(dot(float2(t_s + (si == 0 ? 7.0 : 24.0), 0.0), float2(12.9898, 78.233002))) * 43758.546875);
                        float d0 = (uv_u.y * 0.01 + uv_u.x) * sh + (sh - 0.5);
                        float sc = exp2(log2(max(abs(d0), 1e-9)) * 0.125);
                        if (0.2 >= sh) sc = 2.0 - sc;
                        vig *= sc * 0.5 + 0.5;
                    }
                }
                float hw = frac(sin(dot(float2(t_s + 18.0, 0.0), float2(12.9898, 78.233002))) * 43758.546875);
                int n_bl = (int)max(hw * 8.0 - 2.0, 0.0);
                if (0 < n_bl) {
                    float bx = frac(sin(dot(float2(t_s + 6.0, 0.0), float2(12.9898, 78.233002))) * 43758.546875);
                    float rad = rw * 0.01;
                    float2 dd = float2(bx, 0.0) - uv_u;
                    float a = atan2(dd.y, dd.x);
                    float w = sin(a * bx * 6.2831) * 0.1 + 1.0;
                    float d2 = dot(dd, dd);
                    float r2 = rad * rad;
                    float bl = (d2 < r2 * w) ? 0.2 : exp2(log2(max(d2 - r2 * w, 1e-9)) * 0.0625);
                    float k0 = (1.0 - rw * 0.5) * 0.2 + 0.3;
                    vig *= lerp(k0, 1.0, bl);
                }
                if (1 < n_bl) {
                    float bx = frac(sin(dot(float2(t_s + 25.0, 0.0), float2(12.9898, 78.233002))) * 43758.546875);
                    float by = frac(sin(dot(float2(t_s + 26.0, 0.0), float2(12.9898, 78.233002))) * 43758.546875);
                    float rad = frac(sin(dot(float2(t_s + 27.0, 0.0), float2(12.9898, 78.233002))) * 43758.546875) * 0.01;
                    float2 dd = float2(bx, by) - uv_u;
                    float a = atan2(dd.y, dd.x);
                    float w = sin(a * bx * 6.2831) * 0.1 + 1.0;
                    float d2 = dot(dd, dd);
                    float r2 = rad * rad;
                    float bl = (d2 < r2 * w) ? 0.2 : exp2(log2(max(d2 - r2 * w, 1e-9)) * 0.0625);
                    float k0 = (1.0 - rw * 0.5) * 0.2 + 0.3;
                    vig *= lerp(k0, 1.0, bl);
                }
                float res_l = lum * 0.7 * vig;
                col = float3(res_l, res_l, res_l);
                break;
            }
            case 101: { // CameraFilterPack_Atmosphere_Rain_Pro
                float2 r1xy = uv;
                float r1z = 1.0 - uv.y;
                float2 r0 = float2(r1xy.x, r1z) * gp4;
                r0.x = gp2 * r0.y + r0.x;
                float2 r2uv;
                r2uv.x = r0.x * 3.0 + 0.1;
                float2 r3uv;
                r3uv.x = r2uv.x * 0.65 + 0.1;
                float tS = gen_time * gp3;
                float4 r4 = tS * float4(0.8, 0.01, 1.2, 0.2);
                r2uv.y = r0.y * 3.0 + r4.x;
                r3uv.y = r2uv.y * 0.65 + tS;
                float s1 = gRain.SampleLevel(gNoiseSamp, float2(r2uv.x, 1.0 - r2uv.y), 0.0).x;
                float s2 = gRain.SampleLevel(gNoiseSamp, float2(r3uv.x, 1.0 - r3uv.y), 0.0).x;
                float2 r6uv = float2(r3uv.x * 0.65 + 0.1, r3uv.y * 0.65 + r4.z);
                float iy = gp1 * 0.25;
                float acc = (iy * s2) * 0.5 + (iy * s1) * 0.3;
                float s3 = gRain.SampleLevel(gNoiseSamp, float2(r6uv.x, 1.0 - r6uv.y), 0.0).x;
                acc += (iy * s3) * 0.7;
                float2 r3b = float2(r6uv.x * 0.5 + 0.1, r6uv.y * 0.5 + r4.z);
                float s4 = gRain.SampleLevel(gNoiseSamp, float2(r3b.x, 1.0 - r3b.y), 0.0).x;
                float2 r5uv = float2(r3b.x * 0.4 + 0.1, r3b.y * 0.4 + r4.z);
                float s5 = gRain.SampleLevel(gNoiseSamp, float2(r5uv.x, 1.0 - r5uv.y), 0.0).x;
                acc += (iy * s4) * 0.9 + (iy * s5) * 0.9;
                float3 cD = SceneColAt(clamp(r1xy + acc * gp5, 0.0, 1.0)) + acc;
                float3 c0 = SceneColAt(r1xy);
                float3 r2c = c0 + gp0 * (cD - c0);
                float st = gRain.SampleLevel(gNoiseSamp, float2(r1xy.x * 0.001 + r4.w, 1.0 - r4.y), 0.0).y;
                r2c += 2.0 * (iy * st) * gp6;
                float fi = floor(tS * 32.0);
                float du = r1xy.x * 2.0 + fi * 0.0625 - (tS * gp2) * 0.55;
                float dv = tS * 0.15 + fi * (1.0 / 18.0) + r1z;
                float dropZ = gRain.SampleLevel(gNoiseSamp, float2(du, 1.0 - dv), 0.0).z;
                float2 invR = float2(inv_w, inv_h);
                float4 eA = float4(SceneColAt(clamp(r1xy + float2(-3.0,  3.0) * invR, 0.0, 1.0)), 1.0);
                float4 eB = float4(SceneColAt(clamp(r1xy + float2( 3.0,  3.0) * invR, 0.0, 1.0)), 1.0);
                float4 eC = float4(SceneColAt(clamp(r1xy + float2( 3.0, -3.0) * invR, 0.0, 1.0)), 1.0);
                float4 ed = (abs(eB - eC) + abs(eB - eA)) * 0.5;
                float el = length(ed);
                float3 outC = r2c + gp7 * (dropZ * el);
                col = c0 + gp0 * (outC - c0);
                break;
            }
            case 102: { // CameraFilterPack_TV_ARCADE_Fast
                float t = gp1 * gen_time * (2.0 / 3.0);
                float tf = (t >= -t) ? frac(abs(t)) : -frac(abs(t));
                float4 m = gGenTex[12].SampleLevel(gNoiseSamp, uv, 0.0);
                float d1 = tf * 1.5 - m.y;
                float2 s1 = saturate(d1 * float2(50.0, -50.0));
                s1 = s1 * s1 * (3.0 - 2.0 * s1);
                float w = s1.x + s1.y;
                float d2 = tf * 1.5 - (m.y + 0.04);
                float2 s2 = saturate(d2 * float2(50.0, -50.0));
                s2 = s2 * s2 * (3.0 - 2.0 * s2);
                w = 1.0 - 0.5 * (w + s2.x + s2.y);
                float2 u2;
                u2.x = uv_u.x + (w * gp0) * gp3;
                float ax = abs(uv_u.x) * 0.25;
                u2.y = (ax * ax * gp3 + 1.0) * uv_u.y;
                float3 c3 = SceneColAt(clamp(float2(u2.x, 1.0 - u2.y), 0.0, 1.0));
                float2 u2b = u2 + float2(0.01875, -0.015);
                float3 c2 = SceneColAt(clamp(float2(u2b.x, 1.0 - u2b.y), 0.0, 1.0));
                float3 acc = (c3 + 0.05 + c2 * float3(0.18, 0.15, 0.18)) * (m.z * gp2) * float3(3.46, 3.94, 3.46);
                float sc = sin(u2.y * (1.0 / inv_h) * 1.8 + gen_time * 2.0) * 0.175 + 0.4;
                col = c3 + gp3 * (acc * sc - c3);
                break;
            }
            case 103: { // CameraFilterPack_Pixelisation_OilPaint (EXACT: pixelisation_oilpaint_1.asm)
                float2 oilP = uv_u;
                float2 oilS = gp0 / res;
                float4 r0 = float4(0, 0, 0, 0);
                float4 r1 = float4(oilS, 0, 0);
                float4 r2 = float4(0, 0, 0, 0);
                float4 r3 = float4(0, 0, 0, 0);
                float4 r4 = float4(0, 0, 0, 0);
                float4 r5 = float4(0, 0, 0, 0);
                float4 r6 = float4(0, 0, 0, 0);
                float4 r7 = float4(0, 0, 0, 0);
                float4 r8 = float4(0, 0, 0, 0);
                r0 = float4(SceneColAt(clamp(float2(oilP.x, 1.0 - oilP.y), 0.0, 1.0)), 1.0);
                r2 = float4(r1.xy, r1.xy) * float4(1.0, 0.0, -2.0, -2.0) + float4(oilP, oilP);
                r3 = float4(SceneColAt(clamp(float2(r2.x, 1.0 - r2.y), 0.0, 1.0)), 1.0);
                r2 = float4(SceneColAt(clamp(float2(r2.z, 1.0 - r2.w), 0.0, 1.0)), 1.0);
                r4 = r3 * r3; r3 = r0 + r3; r0 = r0 * r0 + r4;
                r4 = float4(r1.xy, r1.xy) * float4(2.0, 0.0, -4.0, -3.0) + float4(oilP, oilP);
                r5 = float4(SceneColAt(clamp(float2(r4.x, 1.0 - r4.y), 0.0, 1.0)), 1.0);
                r4 = float4(SceneColAt(clamp(float2(r4.z, 1.0 - r4.w), 0.0, 1.0)), 1.0);
                r0 = r5 * r5 + r0; r3 = r3 + r5;
                r5 = float4(r1.xy, r1.xy) * float4(0.0, 1.0, -2.0, -3.0) + float4(oilP, oilP);
                r6 = float4(SceneColAt(clamp(float2(r5.x, 1.0 - r5.y), 0.0, 1.0)), 1.0);
                r5 = float4(SceneColAt(clamp(float2(r5.z, 1.0 - r5.w), 0.0, 1.0)), 1.0);
                r0 = r6 * r6 + r0; r3 = r3 + r6;
                r1.zw = r1.xy + oilP;
                r6 = float4(SceneColAt(clamp(float2(r1.z, 1.0 - r1.w), 0.0, 1.0)), 1.0);
                r0 = r6 * r6 + r0; r3 = r3 + r6;
                r6 = float4(r1.xy, r1.xy) * float4(2.0, 1.0, -4.0, -2.0) + float4(oilP, oilP);
                r7 = float4(SceneColAt(clamp(float2(r6.x, 1.0 - r6.y), 0.0, 1.0)), 1.0);
                r6 = float4(SceneColAt(clamp(float2(r6.z, 1.0 - r6.w), 0.0, 1.0)), 1.0);
                r0 = r7 * r7 + r0; r3 = r3 + r7;
                r7 = float4(r1.xy, r1.xy) * float4(0.0, 2.0, -3.0, -2.0) + float4(oilP, oilP);
                r8 = float4(SceneColAt(clamp(float2(r7.x, 1.0 - r7.y), 0.0, 1.0)), 1.0);
                r7 = float4(SceneColAt(clamp(float2(r7.z, 1.0 - r7.w), 0.0, 1.0)), 1.0);
                r0 = r8 * r8 + r0; r3 = r3 + r8;
                r1.zw = r1.xy * float2(1.0, 2.0) + oilP;
                r8 = float4(SceneColAt(clamp(float2(r1.z, 1.0 - r1.w), 0.0, 1.0)), 1.0);
                r0 = r8 * r8 + r0; r3 = r3 + r8;
                r1.zw = r1.xy * float2(2.0, 2.0) + oilP;
                r8 = float4(r1.xy, r1.xy) * float4(-4.0, -4.0, -3.0, -3.0) + float4(oilP, oilP);
                r1 = float4(SceneColAt(clamp(float2(r1.z, 1.0 - r1.w), 0.0, 1.0)), 1.0);
                r0 = r1 * r1 + r0; r1 = r1 + r3;
                r1 = r1 * 0.11111111; r3 = r1 * r1; r0 = r0 * 0.11111111 - r3;
                r0.x = abs(r0.y) + abs(r0.x); r0.x = abs(r0.z) + r0.x;
                r3 = float4(SceneColAt(clamp(float2(r8.x, 1.0 - r8.y), 0.0, 1.0)), 1.0);
                r8 = float4(SceneColAt(clamp(float2(r8.z, 1.0 - r8.w), 0.0, 1.0)), 1.0);
                r0.yzw = r8.xyz * r8.xyz; r0.yzw = r3.xyz * r3.xyz + r0.yzw; r3.xyz = r3.xyz + r8.xyz;
                r3.xyz = r2.xyz + r3.xyz; r0.yzw = r2.xyz * r2.xyz + r0.yzw;
                r0.yzw = r4.xyz * r4.xyz + r0.yzw; r2.xyz = r4.xyz + r3.xyz; r2.xyz = r8.xyz + r2.xyz;
                r0.yzw = r8.xyz * r8.xyz + r0.yzw; r0.yzw = r5.xyz * r5.xyz + r0.yzw;
                r0.yzw = r6.xyz * r6.xyz + r0.yzw; r0.yzw = r7.xyz * r7.xyz + r0.yzw;
                r0.yzw = r5.xyz * r5.xyz + r0.yzw;
                r2.xyz = r5.xyz + r2.xyz; r2.xyz = r6.xyz + r2.xyz; r2.xyz = r7.xyz + r2.xyz; r2.xyz = r5.xyz + r2.xyz;
                r2.xyz = r2.xyz * 0.11111111; r3.xyz = r2.xyz * r2.xyz;
                r0.yzw = r0.yzw * 0.11111111 - r3.xyz;
                r0.y = abs(r0.z) + abs(r0.y); r0.y = abs(r0.w) + r0.y;
                r0.z = min(r0.y, 100.0); r0.y = (r0.y < 100.0) ? 1.0 : 0.0; r0.x = (r0.x < r0.z) ? 1.0 : 0.0;
                r2.w = 1.0; r2 = (r0.y != 0.0) ? r2 : float4(0, 0, 0, 0);
                col = (r0.x != 0.0) ? r1.xyz : r2.xyz;
                break;
            }
            case 104: { // CameraFilterPack_Distortion_ShockWave (EXACT: distortion_shockwave_1.asm)
                float2 d = uv_u - float2(gp0, gp1);
                float dist = length(d);
                float2 dir = d * rsqrt(max(dot(d, d), 1e-12));
                float curTime = frac(gen_time * gp2);
                float diff = dist - curTime;
                float ringMask = 1.0 - exp2(log2(max(abs(diff * 10.0), 1e-9)) * 0.8);
                float diffUV = diff * ringMask;
                float denom = max(dist * curTime * 40.0, 1e-9);
                bool inRing = (dist <= curTime + 0.1) && (dist >= curTime - 0.1);
                float2 uv2 = inRing ? (uv_u + (dir * diffUV) / denom) : uv_u;
                float3 c = SceneColAt(float2(uv2.x, 1.0 - uv2.y));
                col = inRing ? (c + (c * ringMask) / denom) : c;
                break;
            }
            case 105: { // CameraFilterPack_Noise_TV (EXACT: noise_tv_p1.asm)
                float2 uvs = float2(i.uv.x + gen_time * 10.0, i.uv.y - gen_time * 0.5);
                float3 nzs = gStaticNoise.SampleLevel(gNoiseSamp, uvs, 0.0).rgb;
                col = lerp(col, nzs, gp0);
                break;
            }
            default: break;
        }
    }

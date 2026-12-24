    if (edge_fade > 0.0001) {
        int ek = (int)(edge_kind + 0.5);
        float3 eout = col;
        if (ek == 1) {
            // Edge_BlackLine：5×5 核（中心 24、其余 -1，偏移步长 0.01 屏），sum.r+sum.g+sum.b < 2.4 → 黑
            float3 esum = float3(0.0, 0.0, 0.0);
            [unroll] for (int bi = 0; bi < 5; bi++) {
                [unroll] for (int bj = 0; bj < 5; bj++) {
                    float bw = (bi == 2 && bj == 2) ? 24.0 : -1.0;
                    esum += bw * SceneColAt(i.uv + float2(float(bj - 2), float(bi - 2)) * 0.01);
                }
            }
            eout = (esum.r + esum.g + esum.b < 2.4) ? float3(0.0, 0.0, 0.0) : esum;
        } else if (ek == 2) {
            // Edge_Golden：四角 ±1.5 px，dp3(1/3) 亮度；dx=lum(TR)-lum(BL)、dy=lum(TL)-lum(BR)
            //   g = sqrt(max(|dx|,|dy|))；out = g*(4.5,1.8,-1.5) + (0.1,0.18,0.3)
            float3 gtl = SceneColAt(i.uv + float2(-1.5 * inv_w, -1.5 * inv_h));
            float3 gtr = SceneColAt(i.uv + float2( 1.5 * inv_w, -1.5 * inv_h));
            float3 gbl = SceneColAt(i.uv + float2(-1.5 * inv_w,  1.5 * inv_h));
            float3 gbr = SceneColAt(i.uv + float2( 1.5 * inv_w,  1.5 * inv_h));
            const float G3 = 0.333333;
            float gdx = dot(gtr, G3) - dot(gbl, G3);
            float gdy = dot(gtl, G3) - dot(gbr, G3);
            float gg = sqrt(max(abs(gdx), abs(gdy)));
            eout = gg * float3(4.5, 1.8, -1.5) + float3(0.1, 0.18, 0.3);
        } else if (ek == 3) {
            // Edge_Sobel：3×3，单点值 = length(c)；gx=(BL+2ML+TL)-(BR+2MR+TR)、gy=(BL+2BC+BR)-(TL+2TC+TR)
            float3 sTL = SceneColAt(i.uv + float2(-inv_w,  inv_h));
            float3 sTC = SceneColAt(i.uv + float2(0.0,     inv_h));
            float3 sTR = SceneColAt(i.uv + float2( inv_w,  inv_h));
            float3 sML = SceneColAt(i.uv + float2(-inv_w,  0.0));
            float3 sMR = SceneColAt(i.uv + float2( inv_w,  0.0));
            float3 sBL = SceneColAt(i.uv + float2(-inv_w, -inv_h));
            float3 sBC = SceneColAt(i.uv + float2(0.0,    -inv_h));
            float3 sBR = SceneColAt(i.uv + float2( inv_w, -inv_h));
            float lTL = length(sTL), lTC = length(sTC), lTR = length(sTR);
            float lML = length(sML), lMR = length(sMR);
            float lBL = length(sBL), lBC = length(sBC), lBR = length(sBR);
            float gx = (lBL + 2.0 * lML + lTL) - (lBR + 2.0 * lMR + lTR);
            float gy = (lBL + 2.0 * lBC + lBR) - (lTL + 2.0 * lTC + lTR);
            float gm = sqrt(gx * gx + gy * gy);
            eout = float3(gm, gm, gm);
        } else {
            // Edge_Sigmoid：3×3（中心 8、其余 -1）三通道总和
            //   t = sum/(10-_Gain) - 0.18；v = 1/(1+exp(-12.984256*t))；out = 2*(1-v)
            float3 ssum = SceneColAt(i.uv) * 8.0;
            [unroll] for (int si = -1; si <= 1; si++) {
                [unroll] for (int sj = -1; sj <= 1; sj++) {
                    if (si == 0 && sj == 0) continue;
                    ssum -= SceneColAt(i.uv + float2(float(sj) * inv_w, float(si) * inv_h));
                }
            }
            float stot = ssum.r + ssum.g + ssum.b;
            float st = stot / (10.0 - edge_gain) - 0.18;
            float sv = 1.0 / (1.0 + exp(-12.984256 * st));
            float so = 2.0 * (1.0 - sv);
            eout = float3(so, so, so);
        }
        col = lerp(col, eout, saturate(edge_fade));
    }
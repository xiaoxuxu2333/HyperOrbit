    if (tar_on > 0.5) {
        const float2 K = float2(127.1, 311.7);
        float T = round(tar_time * 12.0);
        // 逐步照抄 asm 的运算顺序：大参数（1e5~1e7）下 1 ulp 的差别就会让 cos 完全换值，
        //   所以不能把 dot/r1 展开成一次 T*T*kN 的常数折叠。
        float argN = (7.2341 * T) * K.x + T * K.y;              // dp2(T*(7.2341,1), K)
        float sc  = cos(argN);
        float n0  = frac(sc * 43758.546875);                    // r0.y = frac(cos)
        // asm: sincos r0.yz, null, r0.yyzy —— dst2=null ⇒ 只有 cos；且 dst.z 用的是
        //   r1.zw = T*(5,1) 那一路的参数（不是同一个 arg）。原先把 n1 当成同一 arg 的 sin 是错的。
        float argB = (5.0 * T) * K.x + T * K.y;
        float n1  = frac(cos(argB) * 43758.546875);
        float P17 = 2.0 * exp(17.0 * log(max(n0, 1.17549435e-38)));

        float4 gq = round(float4(i.uv.x, i.uv.y, i.uv.x, i.uv.y) * float4(24.0, 9.0, 8.0, 4.0)) * T;
        float h2  = frac(cos(dot(gq.xy, K)) * 43758.546875);
        float h3  = frac(cos(dot(gq.zw, K)) * 43758.546875);
        float h2p = h2 * h2; h2p *= h2p; h2p *= h2p;            // h2^8
        float D   = tar_para * h2p * (h3 * h3 * h3) - P17;

        float argA = (T * (7.2341 * T)) * K.x + (T * T) * K.y;  // dp2(T*(7.2341T, T), K)
        float hA   = frac(cos(argA) * 43758.546875);
        float hB   = frac(cos((31.0 * T) * K.x + T * K.y) * 43758.546875);
        // asm: `mul r0.xy, r0.xyxx, l(43758.546875, 0.050000)` —— 同一条 mul 顺手把 D 乘了 0.05
        D *= 0.05;

        float3 src = SceneColAt(i.uv);
        float3 cpos = SceneColAt(clamp(i.uv + float2(hB * D, 0.0), 0.0, 1.0));
        float3 cneg = SceneColAt(clamp(i.uv - float2(n1 * D, 0.0), 0.0, 1.0));
        float3 r3 = float3(src.r, cpos.g, cneg.b);

        float3 r2 = float3(hA, 1.0 - hA * tar_color, 0.5 * hA + 0.5);
        float3 ccol = (r2 * tar_noise - 2.0) * 0.08 + r3;
        col = lerp(src, ccol, tar_fade);
    }
    if (gb_on > 0.5) {
        const float3 GB0 = float3(0.03, 0.16, 0.33);
        const float3 GB1 = float3(0.13, 0.43, 0.37);
        const float3 GB2 = float3(0.47, 0.69, 0.42);
        const float3 GB3 = float3(0.68, 0.79, 0.27);
        float2 gq = (floor(i.uv * float2(160.0, 144.0)) + 0.5) / float2(160.0, 144.0);
        float vb = 1.0 - gq.y;                         // 原版 RT 160x144 下 uv 底原点
        float3 c = SceneColAt(gq) + gb_bright;
        float3 c3 = c * c * c;
        float3 q0 = c3 - GB0 * GB0 * GB0, q1 = c3 - GB1 * GB1 * GB1;
        float3 q2 = c3 - GB2 * GB2 * GB2, q3 = c3 - GB3 * GB3 * GB3;
        float d0 = dot(q0, q0), d1 = dot(q1, q1), d2 = dot(q2, q2), d3 = dot(q3, q3);
        float f0 = (d0 < 1000.0) ? 1.0 : 0.0;
        float m01 = min(d0, 1000.0);
        float B = (d1 < m01) ? 1.0 : 0.0;
        float y2 = (d1 < m01) ? d1 : m01;
        float z2 = 1000.0;
        float C = (d2 < y2) ? 1.0 : 0.0;
        float y3 = (d2 < y2) ? d2 : y2;
        float z3 = (d2 < y2) ? y2 : z2;
        float D = (d3 < y3) ? 1.0 : 0.0;
        float dmin = (d3 < y3) ? d3 : y3;
        float dmax = (d3 < y3) ? y3 : z3;
        float ratio = dmax / max(dmax + dmin, 1e-9);
        // asm: round_ni(sin(round_ni(TimeX))) 后 frc；sincos 分别取 sin(xx)/cos(zz)
        float seed = frac(sin(floor(gb_time)));
        float ax = gq.x * 0.5 + seed;
        float ay = vb * 0.5 + seed;
        float zz = 17.0 * ax + 0.1 * ay;
        float xx = 13.0 * ay + ax;
        float hv = frac((abs(sin(xx)) + 0.1) * (sin(zz) * 10000.0));
        float A = hv * 0.75 + ratio;
        // asm: r0.w = r1.z + r1.w = u + v；再 -2*round_ni((u+v)/2)
        float uv2 = gq.x + vb;
        float sThr = uv2 - 2.0 * floor(uv2 * 0.5);
        float cond = (A < sThr) ? 1.0 : 0.0;
        float3 A0 = f0 * GB0;                                  // in-range 基色
        float3 chainB = (B > 0.5) ? GB1 : A0;                  // r2
        float3 chThen = (D > 0.5) ? ((C > 0.5) ? GB2 : chainB)
                                  : ((C > 0.5) ? chainB : ((B > 0.5) ? A0 : 0.0));
        float3 chElse = (D > 0.5) ? GB3 : ((C > 0.5) ? GB2 : chainB);
        col = (cond > 0.5) ? chThen : chElse;
        if (col.r == 0.0) col = GB0;
    }
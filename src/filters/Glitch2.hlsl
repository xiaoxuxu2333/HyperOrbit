    if (gl2_on > 0.5) {
        // EXACT: gl2_01.asm ps_4_0 逐条落码；cb2.y=_TimeX 时间（shader 未声明 _Glitch），cb4=ScreenResolution。
        // sincos 定论：dst0=sin、dst1=cos（dst 置 null 只丢弃那一路）。
        float2 glpx = float2(uv.x, 1.0 - uv.y);             // L29 归一化底原点坐标
        float3 src = SceneColAt(i.uv);
        float c0 = SceneColAt(float2(0.5, 0.5)).x;         // L27
        float lt1 = c0 < 1.0;                              // L28
        // L30 r1 = px + (100.05, -0.5, -0.5, -0.5)
        float r1x = glpx.x + 100.050003;
        float r1y = glpx.y - 0.5;
        float r1z = glpx.x - 0.5;
        float r1w = glpx.y - 0.5;
        // L32
        float r3x = r1z * 500000.0;
        float r3y = r1w * 500000.0;
        float r3z = r1z * 0.000045;
        float r3w = r1w * 0.000045;
        // L33
        float2 r0yz = lt1 > 0.5 ? float2(r3z, r3w) : float2(r1z, r1w);
        float4 r4 = float4(c0 < 0.2 ? 1.0 : 0.0, c0 < 0.4 ? 1.0 : 0.0, c0 < 0.6 ? 1.0 : 0.0, c0 < 0.8 ? 1.0 : 0.0);  // L34
        r0yz = r4.w > 0.5 ? float2(r3x, r3y) : r0yz;       // L35
        // L36
        float b3x = r1x * 0.00005, b3y = r1y * 0.00005;
        float b3z = r1z * 0.00045, b3w = r1w * 0.00045;
        r0yz = r4.z > 0.5 ? float2(b3z, b3w) : r0yz;       // L37
        r0yz = r4.y > 0.5 ? float2(b3x, b3y) : r0yz;       // L38
        float2 r1xy = r4.x > 0.5 ? float2(r1z, r1w) : r0yz; // L39

        float a3 = SceneColAt(float2(r1xy.x, 0.25)).x;    // L41
        float a4 = SceneColAt(float2(r1xy.x, 0.35)).x;     // L42
        float sa4 = sin(a4);                               // L43 dst0=sin(a4)
        float lz = sin(6.931472 * log(max(a3, 1.17549435e-38))) * 200.0; // L44-47 sin
        float ry = lz * r1xy.x;                            // L48-49 rx/ry/rz
        float rz = lz * r1xy.y;
        float cosc0 = cos(c0);                             // L49 dst1=cos(c0)
        // L50 r3 = r0.x(c0) * (179, 2.25, 0.8468)；三路操作数是中心亮度 c0，不是 uv.x。
        float mad1 = rz * 40005.0 + cosc0;                  // L51
        float smad = sin(mad1);                            // L52 dst0=sin
        float m2 = sa4 * smad + ry;                        // L53
        float rx = (sa4 < 0.5) ? m2 : ry;                   // L54-55
        float sin179 = sin(c0 * 179.0);                    // L56
        float cos225 = cos(c0 * 2.25);                     // L57
        float cos084 = cos(c0 * 0.8468);
        float gx = sin179 * rx;                             // L58
        float gy = sin179 * rz;
        float f1 = frac(gx);                                // L59
        float f2 = frac(gy);
        float n1 = floor(gx);                               // L60 round_ni=floor(-∞)
        float n2 = floor(gy);
        float q = n2 * 59.0 + n1;                           // L61
        float u1 = (3.0 - 2.0 * f1) * f1 * f1;             // L62-64
        float u2 = (3.0 - 2.0 * f2) * f2 * f2;
        float h0 = frac(sin(q) * 43812.175781);             // L66-68
        float g0 = cos225 * 0.4;                            // L67
        float g2 = cos084 * 0.8;
        float hx0 = frac(sin(q + 1.0) * 43812.175781);     // L69-71
        float hy0 = frac(sin(q + 59.0) * 43812.175781);
        float hz0 = frac(sin(q + 60.0) * 43812.175781);
        float t1 = u1 * (hz0 - hy0) + hy0;                  // L72-73
        float nz = u1 * (hx0 - h0) + h0;                    // L74-75
        nz = u2 * (t1 - nz) + nz;                           // L76-77
        g0 = nz * 6.2384 + g0;                              // L78
        g2 = nz * 6.2384 + g2;
        float m3 = cosc0 * nz * 6.238;                      // L79-80
        float gainR = frac(sin(m3) * 43812.175781);         // L81-83
        float gainG = frac(sin(g0) * 43812.175781);         // L84-86 G=sin(g0)
        float gainB = frac(sin(g2) * 43812.175781);         // B=sin(g2)（L84 dst0=sin）
        col = src * (1.0 + gl2_amt * (float3(gainR, gainG, gainB) - 1.0)); // L87-88
    }
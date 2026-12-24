    if (fmod(floor(ws_flags / 1024.0), 2.0) > 0.5) {
        float  cs_m = round(ws_flags / 1048576.0);
        float4 csc = SrcCol4(uv);
        float3 csr;
        if      (cs_m < 0.5) csr = csc.rgb;                                  // 0: (R,G,B)
        else if (cs_m < 1.5) csr = float3(csc.r, csc.b, csc.g);              // 1: (R,B,G)
        else if (cs_m < 2.5) csr = float3(csc.g, csc.b, csc.r);              // 2: (G,B,R)
        else if (cs_m < 3.5) csr = float3(csc.g, csc.r, csc.b);              // 3: (G,R,B)
        else if (cs_m < 4.5) csr = float3(csc.b, csc.g, csc.r);              // 4: (B,G,R)
        else if (cs_m < 5.5) csr = float3(csc.b, csc.r, csc.g);              // 5: (B,R,G)
        else                 csr = float3(1.0, 1.0, 1.0);                    // 其它: 白
        col = csr;
    }
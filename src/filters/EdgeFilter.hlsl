    if (fmod(floor(ws_flags / 512.0 + 0.001), 2.0) > 0.5) {
        float2 tpx = float2(inv_w, inv_h);
        float4 edc = SrcCol4(uv);
        float4 edg = abs(SrcCol4(uv + float2(0.0,  tpx.y))
                       - SrcCol4(uv + float2(0.0, -tpx.y)))
                   + abs(SrcCol4(uv + float2( tpx.x, 0.0))
                       - SrcCol4(uv + float2(-tpx.x, 0.0)));
        float edl = length(edg * 0.5);
        col = edc.rgb + edl * float3(edge_amp_r, edge_amp_g, edge_amp_b);
    }
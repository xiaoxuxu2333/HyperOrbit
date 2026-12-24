    if (fc_on > 0.5) {
        float3 fcc = col;
        float3 fco;
        fco.r = dot(fcc, float3(fc_rr, fc_rg, fc_rb)) + fc_cr;
        fco.g = dot(fcc, float3(fc_gr, fc_gg, fc_gb)) + fc_cg;
        fco.b = dot(fcc, float3(fc_br, fc_bg, fc_bb)) + fc_cb;
        col = fco;
    }
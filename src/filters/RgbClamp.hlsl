    if (rgbc_on > 0.5) {
        float3 rc = SrcCol4(uv).rgb;
        rc.r = max(rc.r, rgbc_r0); rc.g = max(rc.g, rgbc_g0); rc.b = max(rc.b, rgbc_b0);
        rc.r = min(rc.r, rgbc_r1); rc.g = min(rc.g, rgbc_g1); rc.b = min(rc.b, rgbc_b1);
        rc = max(rc, rgbc_s0);
        rc = min(rc, rgbc_s1);
        col = rc;
    }
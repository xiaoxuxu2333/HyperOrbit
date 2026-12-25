    if (fcp_on > 0.5) {
        float3 q = exp2((col - 0.5) * -20.197731);
        q = 1.0 / (q + 1.0);
        q = exp(log(max(q, 1e-9)) * fcp_gamma);
        col = q;
    }
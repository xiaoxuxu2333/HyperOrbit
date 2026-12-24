    if (eg_on > 0.5) {
        float3 egc = col;
        float egL = dot(egc, float3(0.2126, 0.7152, 0.0722));
        float egV = egL + eg_switch * (1.0 - 2.0 * egL);
        float egX = saturate((egV - 0.6) * 3.333334);
        float egS = egX * egX * (3.0 - 2.0 * egX);
        float3 egt = float3(saturate(egV * 8.0 - 6.3), saturate(egS * egS),
                            saturate(egV * egV * egV * 1.7));
        col = egc + eg_fade * (egt - egc);
    }
    if (np_on > 0.5) {
        float g1 = np_gamma, nn = max(np_colors, 1e-6);
        float3 c = max(col, 0.0);
        c = pow(c, g1);
        c = floor(c * nn) / nn;
        c = pow(max(c, 0.0), 1.0 / max(g1, 1e-6));
        col = float3(c.r * 0.399, c.g * np_green, c.b * 0.314);
    }
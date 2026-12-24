    if (pixelate > 0.01) {
        float blocks = 128.0 / max(pixelate, 1e-4);
        uv = float2(floor(uv.x * blocks) / blocks, ceil(uv.y * blocks) / blocks);
    }
    if (abs(tile_x - 1.0) > 0.002 || abs(tile_y - 1.0) > 0.002) {
        float2 t = float2(abs(tile_x) < 0.05 ? (tile_x < 0.0 ? -0.05 : 0.05) : tile_x,
                          abs(tile_y) < 0.05 ? (tile_y < 0.0 ? -0.05 : 0.05) : tile_y);
        float2 u_unity = float2(uv.x, 1.0 - uv.y);
        float2 r = frac(u_unity * t);
        uv = float2(r.x, 1.0 - r.y);
    }
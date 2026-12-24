    if (dc_on > 0.5) {
        float sdc = col.r + col.g + col.b;
        col = lerp(col, col * sdc, dc_col);
    }
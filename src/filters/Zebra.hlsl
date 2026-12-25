    if (zebra_on > 0.5) {
        float2 rw2 = float2(1.0 / inv_w, 1.0 / inv_h);
        float2 tp = float2(i.uv.x * rw2.x, (1.0 - i.uv.y) * rw2.y);
        float2 t0 = tp * float2(1.0, 1.0);   // cb0[3].xy：asm 未引用，取恒 1
        float3 s = col;
        float h = (abs(s.x) + abs(s.y) > 1e-6) ? atan2(s.x, s.y) : 0.0;
        h = h * zebra_value;
        h = h * 0.63661977;
        h = floor(h);                       // round_ni
        h = h * 3.14159265;
        h = h / zebra_value;
        h = h + 1.57079633;
        float ch = cos(h);                  // r3.x = sincos(x).y（cos）
        float cg = sin(h);                  // r2.x = sincos(x).x（sin）→ mov r3.y, r2.x
        float2 d = float2(ch, cg);
        float hue = dot(d, t0);
        float lum = (s.y + s.x + s.z) * zebra_value;
        lum = lum * (1.0 / 3.0);
        lum = floor(lum);                   // round_ni
        lum = lum / zebra_value;
        hue = hue * lum;
        hue = hue * 3.14159265;
        float cosf = cos(hue);              // sincos null, r0.x, r0.x（取 cos）
        float stripe = 0.5 - 0.5 * cosf;
        float len = sqrt(dot(s, s));
        float3 nrm = len > 1e-6 ? s / len : s;
        col = nrm * stripe;
    }
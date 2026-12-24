    if (zebra_on > 0.5) {
        float2 rw2 = float2(1.0 / inv_w, 1.0 / inv_h);
        float2 tp = float2(i.uv.x * rw2.x, (1.0 - i.uv.y) * rw2.y);
        float2 t0 = tp * float2(1.0, 1.0);   // cb0[3].xy：asm 未引用，取恒 1
        float3 s = col;
        float mx = max(abs(s.y), abs(s.x));
        float mn = min(abs(s.y), abs(s.x));
        float z = (mx > 1e-6) ? mn / mx : 0.0;
        float z2 = z * z;
        // asm 里 atan 多项式：f = z2·(z2·(z2·0.020835 - 0.085133) + 0.180141) - 0.330299；f·z - 0.0851...
        float f = z2 * (z2 * 0.020835 - 0.085133) + 0.180141;
        f = z2 * f - 0.330299;
        f = z2 * f + 0.999866;
        f = f * z - 2.0;
        f = f + 1.570796;
        float lt = abs(s.y) < abs(s.x) ? 1.0 : 0.0;
        f = f * lt;
        float h = z * f + f;
        h = h + (s.y < -s.y ? -1.570796 : 0.0);
        float minxy = min(s.y, s.x);
        float maxxy = max(s.y, s.x);
        float sign = ((minxy < -minxy) && (maxxy >= -maxxy)) ? -1.0 : 1.0;
        h = sign * h;
        h = h * zebra_value;
        h = h * 0.636620;
        h = floor(h + 0.5);                 // round_ni
        h = h * 3.141593;
        h = h / zebra_value;
        h = h + 1.570796;
        float ch = sin(h);                  // r2.x = sincos(x).x（sin）
        float cg = cos(h);                  // r3.x = sincos(x).y（cos）
        float2 d = float2(ch, cg);
        float hue = dot(d, t0);
        float lum = (s.y + s.x + s.z) * zebra_value;
        lum = lum * 0.333333;
        lum = floor(lum + 0.5);
        lum = lum / zebra_value;
        hue = hue * lum;
        hue = hue * 3.141593;
        float sinf = sin(hue);              // sincos null, r0.x, r0.x（取 sin）
        float stripe = 0.5 - 0.5 * sinf;
        float len = sqrt(dot(s, s));
        float3 nrm = len > 1e-6 ? s / len : s;
        col = nrm * stripe;
    }
    {
        uint mp = asuint(mars_pack);
        uint mf16 = mp >> 16;
        if (mf16 != 0u && InFilterPass(copy_mode)) {
            float mars_fade = float(mf16 - 1u) * 0.001;
            float d = float(mp & 0xFFFFu) * 0.001;
            if (d <= 0.0) {
                // 原版 dist=0：r1zw=(2.4*lum*d)^4=0，mars.xy = 0/0 = NaN，写 UNORM 归 0；
                //   mars.z = 0*(ny/nw)*d = 0，所以整幅只剩蓝通道（rdc mars_399 帧实测）。
                col = float3(0.0, 0.0, col.b);
            } else {
            float lum = dot(col, float3(0.2126, 0.7152, 0.0722));
            float l2 = lum * lum;
            float r1x = 1.0 - lum * 0.115897 + l2 * 2.583297;
            float3 r2 = float3(0.860118, 1.0, 0.317399)
                      + lum * float3(0.616473, 3.369681, 0.169123)
                      + l2  * float3(2.058259, 11.330322, 0.672771);
            float2 r1zw = (lum * d) * float2(2.4, 1.6);
            r1zw = r1zw * r1zw;
            r1zw = r1zw * r1zw;
            float w = r2.z / r1x;
            float x = r2.x / r2.y;
            float denom = (x + x) - w * 8.0 + 4.0;
            float nx = (x * 3.0) / denom;
            float nw = (w + w) / denom;
            float ny = 1.0 - nx - nw;
            float inv_nw = 1.0 / nw;
            float3 mars;
            mars.x = (r1zw.x * (nx * inv_nw)) / d;
            mars.y = r1zw.y / d;
            mars.z = (r1zw.y * (ny * inv_nw)) * d;
            col = saturate(lerp(col, mars, mars_fade));
            }
        }
    }
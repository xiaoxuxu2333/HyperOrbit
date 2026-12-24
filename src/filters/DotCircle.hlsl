    if (dotc_on > 0.5) {
        float rw = 1.0 / inv_w;
        float rh = 1.0 / inv_h;
        float nn = floor(dotc_n + 0.5);
        if (nn < 1.0) {
            col = float3(0.5, 0.5, 0.5);
        } else {
            float2 t = float2(i.uv.x * rw, (1.0 - i.uv.y) * rh);
            float2 g = floor(t / nn);
            float2 c = g * nn + nn * 0.5;
            if (nn * 0.375 < length(t - c)) {
                col = float3(0.0, 0.0, 0.0);
            } else {
                col = SceneColAt(float2(g.x * nn / rw, 1.0 - g.y * nn / rh));
            }
        }
    }
    if (tun_on > 0.5) {
        // 几何与管线同处向下 v 空间；原版向上公式经 y 取反等价到向下坐标（实测与原版帧对齐）
        float2 p = i.uv;
        float x = 2.0 * p.x - 1.0;
        float y = 2.0 * p.y - 1.0;
        float r = sqrt(x * x + y * y);
        float theta = atan2(y, x) * 0.318309;            // θ/π
        // asm 56: round_ni = floor 向 −∞（DXBC 非就近），不是 HLSL round()
        float rem = theta - tun_int * floor(theta / tun_int);
        float rad = 0.10 / max(r, 1e-6);
        float3 S1 = SceneColAt(float2(0.8 - rad, rem));
        float t = min(2.0 * r, 1.0);
        float k = t * t * (3.0 - 2.0 * t);
        float d = length(p - 0.5);
        float W = -0.05 - tun_val2;
        float mask = saturate((d - tun_val) / W);
        float mp = 1.0 - mask * mask * (3.0 - 2.0 * mask);
        col = col + mp * (S1 * k - col);
    }
    if (hsv_on > 0.5) {
        float sn, cs;
        sincos(hsv_h * 0.01745329, sn, cs);
        float sv = hsv_s * hsv_v;
        float sz = sn * sv;      // r0.z
        float sc = cs * sv;      // r0.x
        float4 A = sz * float4(0.413, 0.300, 0.588, 0.886);   // r1
        float4 B = sz * float4(0.701, 0.587, 0.114, 0.299);   // r2
        float2 ayz = hsv_v * float2(0.299, 0.587) - A.yz;
        float2 axw = hsv_v * float2(0.587, 0.114) + float2(A.x, A.w);
        ayz.x = sc * 1.250 + ayz.x;
        ayz.y = -sc * 1.050 + ayz.y;
        ayz.x = ayz.x * col.r + ayz.y * col.g;
        float z1 = -sc * 0.203 + axw.y;
        float w1 =  sc * 0.035 + axw.x;
        float oZ = z1 * col.b + ayz.x;
        float by = hsv_v * 0.299 + B.x;
        float3 b1 = hsv_v * float3(0.587, 0.114, 0.299) - B.yzw;
        by = sc * 0.168 + by;
        float bz = sc * 0.330 + b1.x;
        by = by * col.r + bz * col.g;
        float bx13 = -sc * 0.497 + b1.y;    // r1.x
        float bz13 = -sc * 0.328 + b1.z;    // r1.z
        float bx = sc * 0.292 + b1.y;
        float oX = bx13 * col.b + by;
        float oY = w1 * col.g + col.r * bz13;
        oY = bx * col.b + oY;
        col = float3(oX, oY, oZ);
    }
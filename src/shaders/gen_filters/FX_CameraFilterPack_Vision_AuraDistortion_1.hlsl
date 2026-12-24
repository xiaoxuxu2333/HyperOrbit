// CameraFilterPack_Vision_AuraDistortion_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_Vision_AuraDistortion_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[7]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[7]; };

float4 FX_CameraFilterPack_Vision_AuraDistortion_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    float4 T_r5;
    T_r0.xy = v0.xy * cb0[6].xy + cb0[6].zw;
    T_r0.zw = T_r0.xy + (-cb0[4].xy);
    T_r1.x = cb0[2].x * cb0[4].z;
    T_r1.y = min(abs(T_r0.z), abs(T_r0.w));
    T_r1.z = max(abs(T_r0.z), abs(T_r0.w));
    T_r1.z = 1.0 / T_r1.z;
    T_r1.y = T_r1.z * T_r1.y;
    T_r1.z = T_r1.y * T_r1.y;
    T_r1.w = T_r1.z * 0.020835 + -0.085133;
    T_r1.w = T_r1.z * T_r1.w + 0.180141;
    T_r1.w = T_r1.z * T_r1.w + -0.330299;
    T_r1.z = T_r1.z * T_r1.w + 0.999866;
    T_r1.w = T_r1.z * T_r1.y;
    T_r2.x = abs(T_r0.z) < abs(T_r0.w) ? 1.0 : 0.0;
    T_r1.w = T_r1.w * -2.0 + 1.570796;
    T_r1.w = asfloat(asint(T_r2.x) & asint(T_r1.w));
    T_r1.y = T_r1.y * T_r1.z + T_r1.w;
    T_r1.z = T_r0.z < (-T_r0.z) ? 1.0 : 0.0;
    T_r1.z = asfloat(asint(T_r1.z) & asint(-3.1415927410125732));
    T_r1.y = T_r1.z + T_r1.y;
    T_r1.z = min(T_r0.z, T_r0.w);
    T_r1.w = max(T_r0.z, T_r0.w);
    T_r1.z = T_r1.z < (-T_r1.z) ? 1.0 : 0.0;
    T_r1.w = T_r1.w >= (-T_r1.w) ? 1.0 : 0.0;
    T_r1.z = asfloat(asint(T_r1.w) & asint(T_r1.z));
    T_r1.y = T_r1.z != 0 ? (-T_r1.y) : T_r1.y;
    T_r1.z = dot(T_r0.zw, T_r0.zw);
    T_r1.z = sqrt(T_r1.z);
    T_r1.w = T_r1.z * cb0[2].y;
    T_r1.w = T_r1.w * 40.0 + -3.0;
    T_r2.x = T_r1.y * 6.0;
    T_r2.x = cos(T_r2.x);
    T_r2.x = T_r1.y + T_r2.x;
    T_r2.x = T_r1.x * 2.0 + T_r2.x;
    T_r2.x = cos(T_r2.x);
    T_r1.w = saturate(T_r2.x * 0.68 + T_r1.w);
    T_r1.y = (-T_r1.z) * cb0[2].y + T_r1.y;
    T_r1.z = 0.0;
    T_r2.x = asfloat(3);
    for (;;) {   // loop
        T_r2.y = (asint(T_r2.x) >= 6) ? 1.0 : 0.0;
        if (T_r2.y != 0) break;
        T_r2.y = (float)(asint(T_r2.x));
        T_r2.z = T_r1.y * T_r2.y + T_r1.x;
        T_r2.zw = T_r0.zw + T_r2.zz;
        T_r2.yz = T_r2.yy + T_r2.zw;
        T_r2.yz = cos(T_r2.yz);
        T_r2.yz = T_r2.yz * float2(0.2, 0.2) + T_r0.zw;
        T_r3.xy = abs(T_r2.yz) * float2(10.0, 10.0);
        T_r3.zw = frac(T_r3.xy);
        T_r3.zw = T_r3.zw + float2(-0.5, -0.5);
        T_r3.xy = round(T_r3.xy);
        T_r2.w = 1.0;
        T_r4.x = -1.0;
        for (;;) {   // loop
            T_r4.z = T_r4.x >= 2.0 ? 1.0 : 0.0;
            if (T_r4.z != 0) break;
            T_r4.z = T_r2.w;
            T_r4.y = -1.0;
            for (;;) {   // loop
                T_r4.w = T_r4.y >= 2.0 ? 1.0 : 0.0;
                if (T_r4.w != 0) break;
                T_r5.xy = T_r3.xy + T_r4.xy;
                T_r5.xy = T_r5.xy + cb0[2].xx;
                T_r5.xy = cos(T_r5.xy);
                T_r4.w = T_r5.y + T_r5.x;
                T_r5.xy = T_r4.ww * float2(0.3, 0.3) + T_r3.zw;
                T_r5.xy = (-T_r4.xy) + T_r5.xy;
                T_r4.w = dot(T_r5.xy, T_r5.xy);
                T_r4.w = sqrt(T_r4.w);
                T_r4.z = min(T_r4.w, T_r4.z);
                T_r4.y = T_r4.y + 1.0;
            }   // endloop
            T_r2.w = T_r4.z;
            T_r4.x = T_r4.x + 1.0;
        }   // endloop
        T_r2.yz = T_r2.yz * float2(14.234, 16.233999);
        T_r2.yz = cos(T_r2.yz);
        T_r2.y = T_r2.z + T_r2.y;
        T_r2.y = T_r2.y * 0.4 + 0.7;
        T_r1.z = T_r2.w * T_r2.y + T_r1.z;
        T_r2.x = asfloat(asint(T_r2.x) + 1);
    }   // endloop
    T_r1.xyz = T_r1.zzz * cb0[3].xyz;
    T_r0.zw = T_r1.ww * T_r1.xy;
    T_r0.z = T_r0.w + T_r0.z;
    T_r0.z = T_r1.z * T_r1.w + T_r0.z;
    T_r0.xy = T_r0.zz * float2(0.333333, 0.333333) + T_r0.xy;
    T_r0.xyzw = t0.Sample(s0, T_r0.xy);
    T_o0.xyz = T_r0.xyz;
    T_o0.w = 1.0;

    return T_o0;
}

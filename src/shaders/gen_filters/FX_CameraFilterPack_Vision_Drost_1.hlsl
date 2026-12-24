// CameraFilterPack_Vision_Drost_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_Vision_Drost_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_CameraFilterPack_Vision_Drost_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    T_r0.xy = v0.xy * cb0[4].xy + cb0[4].zw;
    T_r1.xyzw = float4(T_r0.x, T_r0.y, T_r0.x, T_r0.y) + float4(-0.5, -0.5, -0.5, -0.5);
    T_r0.z = min(abs(T_r1.y), abs(T_r1.x));
    T_r0.w = max(abs(T_r1.y), abs(T_r1.x));
    T_r0.w = 1.0 / T_r0.w;
    T_r0.z = T_r0.w * T_r0.z;
    T_r0.w = T_r0.z * T_r0.z;
    T_r2.x = T_r0.w * 0.020835 + -0.085133;
    T_r2.x = T_r0.w * T_r2.x + 0.180141;
    T_r2.x = T_r0.w * T_r2.x + -0.330299;
    T_r0.w = T_r0.w * T_r2.x + 0.999866;
    T_r2.x = T_r0.w * T_r0.z;
    T_r2.y = abs(T_r1.y) < abs(T_r1.x) ? 1.0 : 0.0;
    T_r2.x = T_r2.x * -2.0 + 1.570796;
    T_r2.x = asfloat(asint(T_r2.y) & asint(T_r2.x));
    T_r0.z = T_r0.z * T_r0.w + T_r2.x;
    T_r0.w = T_r1.y < (-T_r1.y) ? 1.0 : 0.0;
    T_r0.w = asfloat(asint(T_r0.w) & asint(-3.1415927410125732));
    T_r0.z = T_r0.w + T_r0.z;
    T_r0.w = min(T_r1.y, T_r1.x);
    T_r1.x = max(T_r1.y, T_r1.x);
    T_r0.w = T_r0.w < (-T_r0.w) ? 1.0 : 0.0;
    T_r1.x = T_r1.x >= (-T_r1.x) ? 1.0 : 0.0;
    T_r0.w = asfloat(asint(T_r0.w) & asint(T_r1.x));
    T_r0.z = T_r0.w != 0 ? (-T_r0.z) : T_r0.z;
    T_r0.z = T_r0.z + 3.1415;
    T_r0.z = T_r0.z * 0.15916;
    T_r0.z = cb0[2].x * cb0[2].z + T_r0.z;
    T_r0.z = frac(T_r0.z);
    T_r2.xyz = float3(0.0, 0.0, 0.0);
    T_r0.w = 0.0;
    for (;;) {   // loop
        T_r1.x = T_r0.w >= 4.0 ? 1.0 : 0.0;
        if (T_r1.x != 0) break;
        T_r1.x = (-T_r0.z) + T_r0.w;
        T_r1.xy = T_r1.zw * T_r1.xx + float2(0.5, 0.5);
        T_r3.xyzw = t0.Sample(s0, T_r1.xy);
        T_r4.xy = T_r1.xy >= float2(0.0, 0.0) ? 1.0 : 0.0;
        T_r2.w = asfloat(asint(T_r4.y) & asint(T_r4.x));
        T_r1.xy = float2(1.0, 1.0) >= T_r1.xy ? 1.0 : 0.0;
        T_r1.x = asfloat(asint(T_r1.x) & asint(T_r2.w));
        T_r1.x = asfloat(asint(T_r1.y) & asint(T_r1.x));
        T_r1.x = asfloat(asint(T_r1.x) & asint(1.0));
        T_r3.xyz = (-T_r2.xyz) + T_r3.xyz;
        T_r2.xyz = T_r1.xxx * T_r3.xyz + T_r2.xyz;
        T_r0.w = T_r0.w + 1.0;
    }   // endloop
    T_r1.xyzw = t0.Sample(s0, T_r0.xy);
    T_r0.xy = (-T_r0.xy) + float2(0.5, 0.5);
    T_r0.x = dot(T_r0.xy, T_r0.xy);
    T_r0.x = sqrt(T_r0.x);
    T_r0.x = T_r0.x + (-cb0[2].y);
    T_r0.x = saturate(T_r0.x * -4.0);
    T_r0.y = T_r0.x * -2.0 + 3.0;
    T_r0.x = T_r0.x * T_r0.x;
    T_r0.x = (-T_r0.y) * T_r0.x + 1.0;
    T_r0.yzw = (-T_r1.xyz) + T_r2.xyz;
    T_o0.xyz = T_r0.xxx * T_r0.yzw + T_r1.xyz;
    T_o0.w = 1.0;

    return T_o0;
}

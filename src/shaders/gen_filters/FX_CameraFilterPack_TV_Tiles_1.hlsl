// CameraFilterPack_TV_Tiles_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_TV_Tiles_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[6]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[6]; };

float4 FX_CameraFilterPack_TV_Tiles_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    float4 T_r5;
    T_r0.xy = v0.xy * cb0[5].xy + cb0[5].zw;
    T_r0.zw = T_r0.xy * float2(256.0, 256.0) + cb0[2].xx;
    T_r1.xy = (-T_r0.xy) + float2(0.5, 0.5);
    T_r1.x = dot(T_r1.xy, T_r1.xy);
    T_r1.x = sqrt(T_r1.x);
    T_r1.x = T_r1.x + (-cb0[2].w);
    T_r1.y = 1.0 / (-cb0[3].x);
    T_r1.x = saturate(T_r1.y * T_r1.x);
    T_r1.y = T_r1.x * -2.0 + 3.0;
    T_r1.x = T_r1.x * T_r1.x;
    T_r1.x = (-T_r1.y) * T_r1.x + 1.0;
    T_r2.xyzw = t0.Sample(s0, T_r0.xy);
    T_r0.x = cb0[2].y + cb0[2].y;
    T_r1.yzw = float3(0.0, 0.0, 0.0);
    T_r3.xy = T_r0.zw;
    T_r0.y = 0.0;
    for (;;) {   // loop
        T_r2.w = (asint(T_r0.y) >= 6) ? 1.0 : 0.0;
        if (T_r2.w != 0) break;
        T_r3.zw = round(T_r3.xy);
        T_r4.xy = frac(T_r3.xy);
        T_r2.w = dot(T_r3.zw, float2(7.0, 31.0));
        T_r2.w = cb0[2].x * 0.01 + T_r2.w;
        T_r2.w = sin(T_r2.w);
        T_r5.xyzw = T_r2.wwww + float4(0.035, 0.01, 0.0, 0.7);
        T_r5.xyzw = T_r5.xyzw * float4(13.54517, 13.54517, 13.54517, 13.54517);
        T_r5.xyzw = frac(T_r5.xyzw);
        T_r2.w = T_r5.w + -0.45;
        T_r2.w = saturate(T_r2.w * 9.999998);
        T_r3.z = T_r2.w * -2.0 + 3.0;
        T_r2.w = T_r2.w * T_r2.w;
        T_r2.w = T_r2.w * T_r3.z;
        T_r5.xyz = T_r2.www * T_r5.xyz;
        T_r2.w = T_r4.x * T_r4.y;
        T_r2.w = T_r2.w * 16.0;
        T_r3.zw = (-T_r4.xy) + float2(1.0, 1.0);
        T_r2.w = T_r2.w * T_r3.z;
        T_r2.w = T_r3.w * T_r2.w;
        T_r2.w = sqrt(T_r2.w);
        T_r4.xyz = T_r5.xyz * T_r2.www + T_r1.yzw;
        T_r3.xy = T_r3.xy / T_r0.xx;
        T_r1.yzw = T_r4.xyz * float3(0.5, 0.5, 0.5);
        T_r0.y = asfloat(asint(T_r0.y) + 1);
    }   // endloop
    T_r0.xyz = T_r1.yzw * float3(2.5, 2.5, 2.5);
    T_r0.xyz = log2(T_r0.xyz);
    T_r0.xyz = T_r0.xyz * float3(1.0, 1.0, 0.7);
    T_r0.xyz = exp2(T_r0.xyz);
    T_r0.xyz = T_r0.xyz * cb0[2].zzz;
    T_r0.w = T_r1.x * cb0[3].y;
    T_r0.xyz = T_r2.xyz * T_r0.xyz + (-T_r2.xyz);
    T_o0.xyz = T_r0.www * T_r0.xyz + T_r2.xyz;
    T_o0.w = 1.0;

    return T_o0;
}

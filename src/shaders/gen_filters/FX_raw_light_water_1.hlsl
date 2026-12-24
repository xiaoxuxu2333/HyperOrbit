// raw_light_water_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_light_water_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[6]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[6]; };

float4 FX_raw_light_water_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    T_r0.xy = v0.xy * cb0[5].xy + cb0[5].zw;
    T_r0.zw = T_r0.xy + float2(-1.2, -1.2);
    T_r0.zw = T_r0.zw * cb0[4].yy + float2(-10.0, -10.0);
    T_r1.xy = cb0[2].xx * float2(-2.0, -2.0) + (-T_r0.zw);
    T_r1.zw = cb0[2].xx * float2(-2.0, -2.0) + float2(T_r0.w, T_r0.z);
    T_r1.yz = sin(T_r1.yy);
    T_r1.xw = cos(T_r1.xx);
    T_r2.xy = T_r1.zw + T_r1.xy;
    T_r1.xy = T_r0.zw + T_r2.xy;
    T_r1.xy = cb0[2].xx * float2(-2.0, -2.0) + T_r1.xy;
    T_r1.x = sin(T_r1.x);
    T_r1.y = cos(T_r1.y);
    T_r1.y = T_r1.y * 100.0;
    T_r2.y = T_r0.w / T_r1.y;
    T_r0.w = T_r1.x * 100.0;
    T_r2.x = T_r0.z / T_r0.w;
    T_r0.z = dot(T_r2.xy, T_r2.xy);
    T_r0.z = sqrt(T_r0.z);
    T_r0.z = 1.2 / T_r0.z;
    T_r0.z = T_r0.z + 0.2;
    T_r0.z = T_r0.z * cb0[4].z;
    T_r0.z = T_r0.z * 0.666667;
    T_r0.z = sqrt(T_r0.z);
    T_r0.z = (-T_r0.z) + 1.5;
    T_r1.xyz = T_r0.zzz * T_r0.zzz + float3(0.0, 0.3, 0.5);
    T_r0.z = T_r1.x * cb0[4].x;
    T_r2.x = T_r0.z * 0.285714;
    T_r2.y = 0.0;
    T_r0.xy = T_r0.xy + T_r2.xy;
    T_r0.xyzw = t0.Sample(s0, T_r0.xy);
    T_o0.xyz = T_r1.xyz * cb0[4].xxx + T_r0.xyz;
    T_o0.w = T_r0.w;

    return T_o0;
}

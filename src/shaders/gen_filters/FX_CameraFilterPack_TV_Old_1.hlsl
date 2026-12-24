// CameraFilterPack_TV_Old_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_TV_Old_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[4]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[4]; };

float4 FX_CameraFilterPack_TV_Old_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    T_r0.xy = v0.xy * cb0[3].xy + cb0[3].zw;
    T_r0.z = T_r0.x / T_r0.y;
    T_r0.z = T_r0.z * T_r0.x;
    T_r0.z = T_r0.z * 200.0;
    T_r1.x = round(T_r0.z);
    T_r0.zw = T_r0.yy * float2(6.0, 200.0);
    T_r1.y = round(T_r0.w);
    T_r0.z = cb0[2].x * 5.6 + T_r0.z;
    T_r0.z = sin(T_r0.z);
    T_r0.z = T_r0.z + 1.25;
    T_r1.xy = T_r1.xy * cb0[2].xx;
    T_r1.xy = T_r1.xy * float2(0.001, 0.001);
    T_r0.w = dot(T_r1.xy, float2(12.9898, 78.233002));
    T_r0.w = sin(T_r0.w);
    T_r0.w = T_r0.w * 43758.546875;
    T_r0.w = frac(T_r0.w);
    T_r0.w = T_r0.w + 0.5;
    T_r0.zw = min(T_r0.zw, float2(1.0, 1.0));
    T_r1.x = T_r0.w + -0.75;
    T_r0.w = T_r0.w + (-T_r1.x);
    T_r0.z = T_r0.z * T_r0.w + T_r1.x;
    T_r1.xyzw = t0.Sample(s0, T_r0.xy);
    T_r0.xy = T_r0.xy + float2(-0.5, -0.5);
    T_r0.x = dot(T_r0.xy, T_r0.xy);
    T_r0.x = sqrt(T_r0.x);
    T_r0.x = log2(T_r0.x);
    T_r0.x = T_r0.x * 2.1;
    T_r0.x = exp2(T_r0.x);
    T_r0.x = (-T_r0.x) * 2.8 + 1.0;
    T_r2.xy = T_r0.zz * T_r1.xx;
    T_r2.z = T_r0.z * T_r1.x + 0.052;
    T_o0.xyz = T_r0.xxx * T_r2.xyz;
    T_o0.w = 1.0;

    return T_o0;
}

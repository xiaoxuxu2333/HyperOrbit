// CameraFilterPack_FX_InverChromiLum_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_FX_InverChromiLum_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_CameraFilterPack_FX_InverChromiLum_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    T_r0.xy = v0.xy * cb0[4].xy + cb0[4].zw;
    T_r0.xyzw = t0.Sample(s0, T_r0.xy);
    T_r0.w = max(abs(T_r0.y), abs(T_r0.x));
    T_r0.w = 1.0 / T_r0.w;
    T_r1.x = min(abs(T_r0.y), abs(T_r0.x));
    T_r0.w = T_r0.w * T_r1.x;
    T_r1.x = T_r0.w * T_r0.w;
    T_r1.y = T_r1.x * 0.020835 + -0.085133;
    T_r1.y = T_r1.x * T_r1.y + 0.180141;
    T_r1.y = T_r1.x * T_r1.y + -0.330299;
    T_r1.x = T_r1.x * T_r1.y + 0.999866;
    T_r1.y = T_r0.w * T_r1.x;
    T_r1.y = T_r1.y * -2.0 + 1.570796;
    T_r1.z = abs(T_r0.y) < abs(T_r0.x) ? 1.0 : 0.0;
    T_r1.y = asfloat(asint(T_r1.z) & asint(T_r1.y));
    T_r0.w = T_r0.w * T_r1.x + T_r1.y;
    T_r1.x = T_r0.y < (-T_r0.y) ? 1.0 : 0.0;
    T_r1.x = asfloat(asint(T_r1.x) & asint(-3.1415927410125732));
    T_r0.w = T_r0.w + T_r1.x;
    T_r1.x = min(T_r0.y, T_r0.x);
    T_r1.x = T_r1.x < (-T_r1.x) ? 1.0 : 0.0;
    T_r1.y = max(T_r0.y, T_r0.x);
    T_r1.y = T_r1.y >= (-T_r1.y) ? 1.0 : 0.0;
    T_r1.x = asfloat(asint(T_r1.y) & asint(T_r1.x));
    T_r1.y = T_r1.x != 0 ? T_r0.w : (-T_r0.w);
    T_r0.w = T_r1.y * 0.63662;
    T_r0.x = T_r0.y + T_r0.x;
    T_r0.x = T_r0.z + T_r0.x;
    T_r0.x = T_r0.x * 2.094393;
    T_r0.x = sin(T_r0.x);
    T_r2.x = cos(T_r0.x);
    T_r0.y = T_r2.x * 0.5 + 0.5;
    T_r0.x = T_r0.x * 0.5 + 0.5;
    T_r1.xz = float2(T_r0.y, T_r0.x) * T_r0.ww;
    T_o0.xyz = T_r1.xyz * float3(2.0, 0.127324, 2.0);
    T_o0.w = 1.0;

    return T_o0;
}

// blizzard_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\blizzard_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[6]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t1/s1, t0/s0
Texture2D t0 : register(t0);
Texture2D t1 : register(t1);
SamplerState s0 : register(s0);
SamplerState s1 : register(s1);
cbuffer CB0 : register(b0) { float4 cb0[6]; };

float4 FX_blizzard_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    T_r0.x = cb0[2].x * cb0[2].z + v0.y;
    T_r0.y = cb0[2].z * cb0[2].x;
    T_r0.z = sin(T_r0.y);
    T_r0.z = T_r0.z * T_r0.y;
    T_r0.zw = T_r0.zz * float2(0.0625, 0.5) + float2(1.0, 1.0);
    T_r1.x = T_r0.z + v0.x;
    T_r1.y = T_r0.y * 0.0625 + T_r1.x;
    T_r1.y = sin(T_r1.y);
    T_r1.y = T_r1.y * 0.0625 + T_r0.y;
    T_r1.x = (-T_r1.y) + T_r1.x;
    T_r0.z = T_r0.z * T_r1.x;
    T_r1.y = T_r0.z * 0.03125 + T_r0.x;
    T_r0.xz = T_r1.xy * cb0[2].ww;
    T_r1.xyzw = t1.Sample(s1, float2(T_r0.x, T_r0.z));
    T_r0.xz = T_r0.yy * float2(0.5, 0.333333);
    T_r1.yz = sin(T_r0.xx);
    T_r1.yz = float2(T_r0.x, T_r0.z) * T_r1.yz;
    T_r1.yz = T_r1.yz * float2(0.25, 0.333333) + float2(1.0, 1.0);
    T_r1.w = T_r1.z * 0.1;
    T_r1.w = sin(T_r1.w);
    T_r1.x = T_r1.w * T_r1.x;
    T_r1.x = max(T_r1.x, 0.0);
    T_r1.y = T_r1.y + v0.x;
    T_r1.w = T_r0.y * 0.0625 + T_r1.y;
    T_r1.w = sin(T_r1.w);
    T_r0.x = T_r1.w * 0.125 + T_r0.x;
    T_r2.x = (-T_r0.x) + T_r1.y;
    T_r0.x = cb0[5].y < 0.0 ? 1.0 : 0.0;
    T_r1.y = (-v0.y) + 1.0;
    T_r0.x = T_r0.x != 0 ? v0.y : T_r1.y;
    T_r2.y = T_r0.y * 0.5 + T_r0.x;
    T_r1.yw = T_r2.xy * cb0[2].ww;
    T_r2.xyzw = t1.Sample(s1, float2(T_r1.y, T_r1.w));
    T_r1.x = T_r1.x + T_r2.y;
    T_r1.y = v0.x;
    T_r1.w = T_r1.y * 2.0 + T_r0.w;
    T_r1.y = T_r1.y * 0.5 + T_r1.z;
    T_r1.z = T_r1.z * 0.015625 + 2.0;
    T_r1.z = sin(T_r1.z);
    T_r2.x = T_r0.y * 0.083333 + T_r1.w;
    T_r2.x = sin(T_r2.x);
    T_r2.x = T_r2.x * 0.125 + T_r0.y;
    T_r0.y = T_r0.y * 0.055556 + T_r1.y;
    T_r0.y = sin(T_r0.y);
    T_r0.y = T_r0.y * 0.083333 + T_r0.z;
    T_r3.y = T_r0.x * 0.5 + T_r0.z;
    T_r0.x = T_r0.x + T_r0.x;
    T_r0.x = cb0[2].x * cb0[2].z + T_r0.x;
    T_r3.x = (-T_r0.y) + T_r1.y;
    T_r0.yz = T_r3.xy * cb0[2].ww;
    T_r3.xyzw = t1.Sample(s1, T_r0.yz);
    T_r2.x = T_r1.w + (-T_r2.x);
    T_r0.y = T_r0.w * T_r2.x;
    T_r2.y = T_r0.y * 0.015625 + T_r0.x;
    T_r0.xy = T_r2.xy * cb0[2].ww;
    T_r0.xyzw = t1.Sample(s1, T_r0.xy);
    T_r0.x = T_r1.z * T_r0.z;
    T_r0.x = max(T_r0.x, 0.0);
    T_r0.x = T_r0.x + T_r1.x;
    T_r0.x = T_r3.y * 2.0 + T_r0.x;
    T_r0.x = T_r0.x * cb0[3].x;
    T_r1.xyzw = t0.Sample(s0, v0.xy);
    T_o0.xyz = T_r0.xxx * float3(0.25, 0.25, 0.25) + T_r1.xyz;
    T_o0.w = 1.0;

    return T_o0;
}

// CameraFilterPack_TV_Horror_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_TV_Horror_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0, t1/s1
Texture2D t0 : register(t0);
Texture2D t1 : register(t1);
SamplerState s0 : register(s0);
SamplerState s1 : register(s1);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_CameraFilterPack_TV_Horror_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    T_r0.xy = v0.xy * cb0[4].xy + cb0[4].zw;
    T_r1.xyzw = t0.Sample(s0, T_r0.xy);
    T_r0.w = T_r1.y + T_r1.x;
    T_r0.w = T_r1.z + T_r0.w;
    T_r0.w = T_r1.y * T_r0.w;
    T_r0.w = T_r0.w * 0.333333;
    T_r0.w = T_r0.w / T_r1.z;
    T_r0.w = T_r1.x + T_r0.w;
    T_r2.x = sin(cb0[2].x);
    T_r2.x = T_r2.x * 12.0;
    T_r2.x = round(T_r2.x);
    T_r0.z = T_r2.x * 0.0625;
    T_r2.xy = cb0[2].zz * float2(-0.5, -0.5) + float2(T_r0.x, T_r0.z);
    T_r3.xyzw = t1.Sample(s1, T_r0.xy);
    T_r0.xy = T_r1.xy * cb0[2].zz + T_r2.xy;
    T_r2.xyzw = t1.Sample(s1, T_r0.xy);
    T_r0.xyzw = T_r0.wwww * T_r2.xyzw;
    T_r0.xyzw = T_r0.xyzw * T_r3.xyzw + (-T_r1.xyzw);
    T_o0.xyzw = cb0[2].yyyy * T_r0.xyzw + T_r1.xyzw;

    return T_o0;
}

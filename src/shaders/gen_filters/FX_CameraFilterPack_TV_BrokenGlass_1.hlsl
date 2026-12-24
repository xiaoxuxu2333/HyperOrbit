// CameraFilterPack_TV_BrokenGlass_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_TV_BrokenGlass_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[7]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s1, t1/s0
Texture2D t0 : register(t0);
Texture2D t1 : register(t1);
SamplerState s0 : register(s0);
SamplerState s1 : register(s1);
cbuffer CB0 : register(b0) { float4 cb0[7]; };

float4 FX_CameraFilterPack_TV_BrokenGlass_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    T_r0.x = cb0[5].y < 0.0 ? 1.0 : 0.0;
    T_r1.xy = v0.xy * cb0[6].xy + cb0[6].zw;
    T_r0.y = (-T_r1.y) + 1.0;
    T_r1.z = T_r0.x != 0 ? T_r0.y : T_r1.y;
    T_r0.xy = float2(T_r1.x, T_r1.z) * float2(0.5, 0.5);
    T_r0.xyzw = t0.Sample(s1, T_r0.xy);
    T_r2.xyzw = float4(T_r1.x, T_r1.z, T_r1.x, T_r1.z) * float4(0.5, 0.5, 0.5, 0.5) + float4(0.5, 0.0, 0.5, 0.5);
    T_r1.zw = float2(T_r1.x, T_r1.z) * float2(0.5, 0.5) + float2(0.0, 0.5);
    T_r3.xyzw = t0.Sample(s1, T_r1.zw);
    T_r4.xyzw = t0.Sample(s1, T_r2.xy);
    T_r2.xyzw = t0.Sample(s1, T_r2.zw);
    T_r4.xyz = T_r4.xyz * cb0[3].xxx;
    T_r0.xyz = T_r0.xyz * cb0[3].yyy + T_r4.xyz;
    T_r0.xyz = T_r2.xyz * cb0[3].zzz + T_r0.xyz;
    T_r0.xyz = T_r3.xyz * cb0[2].www + T_r0.xyz;
    T_r1.xy = T_r0.xx * float2(0.001953, 0.001953) + T_r1.xy;
    T_r1.xyzw = t1.Sample(s0, T_r1.xy);
    T_o0.xyz = T_r0.xyz * cb0[2].zzz + T_r1.xyz;
    T_o0.w = 1.0;

    return T_o0;
}

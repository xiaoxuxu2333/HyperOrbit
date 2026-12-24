// CameraFilterPack_FX_Hypno_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_FX_Hypno_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[6]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[6]; };

float4 FX_CameraFilterPack_FX_Hypno_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    T_r0.x = cb0[2].y * cb0[2].x;
    T_r0.y = T_r0.x * 3.0;
    T_r0.xy = sin(T_r0.xy);
    T_r0.x = cb0[2].x * cb0[2].y + T_r0.x;
    T_r0.x = sin(T_r0.x);
    T_r1.x = cos(T_r0.x);
    T_r0.y = T_r0.y + 2.0;
    T_r0.zw = v0.xy * cb0[5].xy + cb0[5].zw;
    T_r1.yz = float2(T_r0.w, T_r0.z) * float2(2.0, 2.0) + float2(-1.0, -1.0);
    T_r2.xyzw = t0.Sample(s0, T_r0.zw);
    T_r0.zw = T_r1.yz * T_r1.yz;
    T_r1.yz = T_r0.zw * T_r0.xx;
    T_r3.xz = T_r1.xx * T_r0.ww + (-T_r1.yy);
    T_r3.y = T_r1.x * T_r0.z + T_r1.z;
    T_r0.xyz = T_r0.yyy * T_r3.xyz;
    T_r1.xyz = float3(T_r0.z, T_r0.y, T_r0.z) * float3(6.666667, 6.666667, 1.666667);
    T_r1.xyz = round(T_r1.xyz);
    T_r0.xzw = (-float3(T_r1.z, T_r1.x, T_r1.y)) * float3(0.6, 0.15, 0.15) + float3(T_r0.z, T_r0.x, T_r0.y);
    T_r1.xyzw = float4(T_r0.z, T_r0.z, T_r0.w, T_r0.w) + float4(-0.02, -0.06, -0.02, -0.06);
    T_r1.xyzw = saturate(T_r1.xyzw * float4(33.333332, 50.0, 33.333332, 50.0));
    T_r3.xyzw = T_r1.xyzw * float4(-2.0, -2.0, -2.0, -2.0) + float4(3.0, 3.0, 3.0, 3.0);
    T_r1.xyzw = T_r1.xyzw * T_r1.xyzw;
    T_r1.xz = float2(T_r1.x, T_r1.z) * float2(T_r3.x, T_r3.z);
    T_r1.yw = (-float2(T_r3.y, T_r3.w)) * float2(T_r1.y, T_r1.w) + float2(1.0, 1.0);
    T_r1.xy = float2(T_r1.y, T_r1.w) * float2(T_r1.x, T_r1.z);
    T_r1.x = T_r1.y + T_r1.x;
    T_r1.y = T_r0.y + T_r0.y;
    T_r1.y = round(T_r1.y);
    T_r0.z = (-T_r1.y) * 0.5 + T_r0.y;
    T_r0.w = 1.0;
    T_r0.xyz = float3(T_r0.x, T_r0.z, T_r0.w) * T_r1.xxx;
    T_r1.xy = T_r0.xy * cb0[2].zw;
    T_r1.z = T_r0.z * cb0[3].x;
    T_o0.xyz = abs(T_r1.xyz) + T_r2.xyz;
    T_o0.w = 1.0;

    return T_o0;
}

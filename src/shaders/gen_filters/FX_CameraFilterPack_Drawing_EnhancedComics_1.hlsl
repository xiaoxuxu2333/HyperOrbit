// CameraFilterPack_Drawing_EnhancedComics_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_Drawing_EnhancedComics_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[8]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[8]; };

float4 FX_CameraFilterPack_Drawing_EnhancedComics_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    T_r0.xy = cb0[5].xx + cb0[6].yz;
    T_r0.y = T_r0.y + 0.1;
    T_r0.y = (-T_r0.x) + T_r0.y;
    T_r0.y = 1.0 / T_r0.y;
    T_r0.zw = v0.xy * cb0[7].xy + cb0[7].zw;
    T_r1.xyzw = t0.Sample(s0, T_r0.zw);
    T_r0.z = T_r1.y + T_r1.x;
    T_r0.z = T_r1.z + T_r0.z;
    T_r0.x = T_r0.z * 0.333333 + (-T_r0.x);
    T_r0.x = saturate(T_r0.y * T_r0.x);
    T_r0.y = T_r0.x * -2.0 + 3.0;
    T_r0.x = T_r0.x * T_r0.x;
    T_r0.x = T_r0.x * T_r0.y;
    T_r2.x = 1.0;
    T_r2.yz = cb0[6].xx;
    T_r0.yzw = T_r1.xyz * float3(8.88, 8.88, 8.88) + (-float3(T_r2.x, T_r2.z, T_r2.z));
    T_r0.yzw = T_r0.yzw * float3(8.39, 8.39, 8.39) + T_r2.xyz;
    T_r0.y = cb0[5].y < T_r0.y ? 1.0 : 0.0;
    T_r0.zw = T_r0.zw < cb0[5].zw ? 1.0 : 0.0;
    T_r0.y = asfloat(asint(T_r0.z) & asint(T_r0.y));
    T_r0.y = asfloat(asint(T_r0.w) & asint(T_r0.y));
    T_o0.xyz = T_r0.yyy != 0 ? cb0[4].xyz : T_r0.xxx;
    T_o0.w = 1.0;

    return T_o0;
}

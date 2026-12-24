// CameraFilterPack_FX_Hexagon_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_FX_Hexagon_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_CameraFilterPack_FX_Hexagon_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    T_r0.xy = v0.xy * cb0[4].xy + cb0[4].zw;
    T_r0.z = T_r0.x * 36.082848;
    T_r1.xz = round(T_r0.zz);
    T_r0.z = T_r1.z * 0.5;
    T_r0.w = T_r0.z >= (-T_r0.z) ? 1.0 : 0.0;
    T_r0.z = frac(abs(T_r0.z));
    T_r0.z = T_r0.w != 0 ? T_r0.z : (-T_r0.z);
    T_r0.y = (-T_r0.z) * 0.032 + T_r0.y;
    T_r0.x = (-T_r1.z) * 0.027714 + T_r0.x;
    T_r0.z = T_r0.y * 31.25;
    T_r1.y = round(T_r0.z);
    T_r2.xz = T_r1.zz + float2(-1.0, -1.0);
    T_r0.z = T_r2.z * 0.5;
    T_r0.w = T_r0.z >= (-T_r0.z) ? 1.0 : 0.0;
    T_r0.z = frac(abs(T_r0.z));
    T_r0.z = T_r0.w != 0 ? T_r0.z : (-T_r0.z);
    T_r0.z = (-T_r0.z) * 2.0 + T_r1.y;
    T_r0.y = (-T_r1.y) * 0.032 + T_r0.y;
    T_r0.w = 0.016 < T_r0.y ? 1.0 : 0.0;
    T_r0.y = (-T_r0.y) * 31.249998 + 0.5;
    T_r0.y = abs(T_r0.y) * 0.018476;
    T_r0.x = T_r0.y < T_r0.x ? 1.0 : 0.0;
    T_r0.y = asfloat(asint(T_r0.w) & asint(1.0));
    T_r2.y = T_r0.y + T_r0.z;
    T_r0.xyz = T_r0.xxx != 0 ? T_r1.xyz : T_r2.xyz;
    T_r0.xyz = T_r0.xyz * float3(0.027713, 0.032, 0.5);
    T_r1.x = T_r0.z >= (-T_r0.z) ? 1.0 : 0.0;
    T_r0.z = frac(abs(T_r0.z));
    T_r0.z = T_r1.x != 0 ? T_r0.z : (-T_r0.z);
    T_r0.w = T_r0.z * 0.032 + T_r0.y;
    T_o0.xyzw = t0.Sample(s0, float2(T_r0.x, T_r0.w));

    return T_o0;
}

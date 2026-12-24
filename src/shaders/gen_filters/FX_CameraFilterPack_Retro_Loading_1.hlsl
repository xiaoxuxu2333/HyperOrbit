// CameraFilterPack_Retro_Loading_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_Retro_Loading_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[6]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[6]; };

float4 FX_CameraFilterPack_Retro_Loading_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    T_r0.x = cb0[2].x + 1.0;
    T_r0.x = round(T_r0.x);
    T_r0.y = cb0[2].y * cb0[2].x;
    T_r0.x = T_r0.y * 50.0 + T_r0.x;
    T_r0.xy = T_r0.xy * float2(0.000667, 10.0);
    T_r1.x = round(T_r0.y);
    T_r0.y = T_r0.x >= (-T_r0.x) ? 1.0 : 0.0;
    T_r0.x = frac(abs(T_r0.x));
    T_r0.x = T_r0.y != 0 ? (-T_r0.x) : T_r0.x;
    T_r0.x = T_r0.x * 30.0;
    T_r0.y = T_r0.x >= (-T_r0.x) ? 1.0 : 0.0;
    T_r0.z = frac(abs(T_r0.x));
    T_r0.x = round(T_r0.x);
    T_r0.x = (-T_r0.x) + 30.0;
    T_r0.y = T_r0.y != 0 ? (-T_r0.z) : T_r0.z;
    T_r0.y = T_r0.y * 50.0;
    T_r0.zw = v0.xy * cb0[5].xy + cb0[5].zw;
    T_r1.zw = T_r0.zw * float2(50.0, 30.0);
    T_r2.xyzw = t0.Sample(s0, T_r0.zw);
    T_r0.zw = round(T_r1.zw);
    T_r0.y = T_r0.z >= T_r0.y ? 1.0 : 0.0;
    T_r0.z = T_r0.w + 1.0;
    T_r0.z = T_r0.z >= T_r0.x ? 1.0 : 0.0;
    T_r0.x = T_r0.w >= T_r0.x ? 1.0 : 0.0;
    T_r0.xz = asfloat(asint(float2(T_r0.x, T_r0.z)) & asint(float2(1.0, 1.0)));
    T_r0.y = T_r0.y != 0 ? T_r0.z : 0.0;
    T_r0.x = T_r0.y + T_r0.x;
    T_r0.x = min(T_r0.x, 1.0);
    T_r0.y = cb0[2].x * 10.0;
    T_r1.y = round(T_r0.y);
    T_r0.yz = T_r1.xy * float2(-1.0, 0.0);
    T_r1.x = T_r0.w * 0.5;
    T_r0.w = sin(T_r0.w);
    T_r0.w = T_r0.w * 10000.0;
    T_r0.w = frac(T_r0.w);
    T_r1.y = T_r1.x >= (-T_r1.x) ? 1.0 : 0.0;
    T_r1.x = frac(abs(T_r1.x));
    T_r1.x = T_r1.y != 0 ? (-T_r1.x) : T_r1.x;
    T_r1.x = T_r1.x >= 0.5 ? 1.0 : 0.0;
    T_r1.x = T_r1.x != 0 ? -1.0 : 1.0;
    T_r0.yz = T_r0.yz * T_r1.xx;
    T_r0.yz = T_r0.yz * T_r0.ww + T_r1.zw;
    T_r0.w = frac(T_r1.w);
    T_r0.w = T_r0.w >= 0.1 ? 1.0 : 0.0;
    T_r1.xy = round(T_r0.yz);
    T_r1.x = dot(T_r1.xy, float2(12.9898, 78.233002));
    T_r1.x = sin(T_r1.x);
    T_r1.x = T_r1.x * 43758.546875;
    T_r1.x = frac(T_r1.x);
    T_r1.y = T_r0.x * T_r1.x;
    T_r3.xyzw = float4(T_r0.y, T_r0.z, T_r0.y, T_r0.z) + float4(0.1, 0.0, -0.1, -0.0);
    T_r0.y = frac(T_r0.y);
    T_r0.y = T_r0.y >= 0.1 ? 1.0 : 0.0;
    T_r0.yw = asfloat(asint(float2(T_r0.y, T_r0.w)) & asint(float2(1.0, 1.0)));
    T_r0.y = T_r0.w * T_r0.y;
    T_r3.xyzw = round(T_r3.xyzw);
    T_r0.z = dot(T_r3.xy, float2(12.9898, 78.233002));
    T_r0.w = dot(T_r3.zw, float2(12.9898, 78.233002));
    T_r0.zw = sin(T_r0.zz);
    T_r0.zw = T_r0.zw * float2(43758.546875, 43758.546875);
    T_r0.zw = frac(T_r0.zw);
    T_r1.xz = T_r0.zw * T_r0.xx;
    T_r0.xzw = T_r1.xyz * T_r1.xyz;
    T_r0.xzw = float3(T_r0.x, T_r0.z, T_r0.w) * float3(4.0, 4.0, 4.0);
    T_r0.xzw = min(float3(T_r0.x, T_r0.z, T_r0.w), float3(1.0, 1.0, 1.0));
    T_r1.xyz = float3(T_r0.x, T_r0.z, T_r0.w) * float3(-2.0, -2.0, -2.0) + float3(3.0, 3.0, 3.0);
    T_r0.xzw = float3(T_r0.x, T_r0.z, T_r0.w) * float3(T_r0.x, T_r0.z, T_r0.w);
    T_r0.xzw = float3(T_r0.x, T_r0.z, T_r0.w) * T_r1.xyz;
    T_r0.xzw = float3(T_r0.x, T_r0.z, T_r0.w) >= float3(0.25, 0.25, 0.25) ? 1.0 : 0.0;
    T_r0.xzw = asfloat(asint(float3(T_r0.x, T_r0.z, T_r0.w)) & asint(float3(1.0, 1.0, 1.0)));
    T_o0.xyz = float3(T_r0.x, T_r0.z, T_r0.w) * T_r0.yyy + T_r2.xyz;
    T_o0.w = 1.0;

    return T_o0;
}

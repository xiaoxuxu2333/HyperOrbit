// CameraFilterPack_Drawing_Manga_Color_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_Drawing_Manga_Color_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[6]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[6]; };

float4 FX_CameraFilterPack_Drawing_Manga_Color_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    T_r0.xy = v0.xy * cb0[5].xy + cb0[5].zw;
    T_r0.zw = cb0[4].xx * float2(0.001953, -0.001953) + T_r0.xy;
    T_r1.xyzw = t0.Sample(s0, T_r0.zw);
    T_r0.z = dot(T_r1.xyzw, float4(0.1125, 0.22125, 0.04125, 0.25));
    T_r1.xy = (-cb0[4].xx) * float2(0.001953, 0.001953) + T_r0.xy;
    T_r1.xyzw = t0.Sample(s0, T_r1.xy);
    T_r0.w = dot(T_r1.xyzw, float4(0.1125, 0.22125, 0.04125, 0.25));
    T_r0.z = T_r0.z * 4.0 + (-T_r0.w);
    T_r0.z = T_r0.w * -3.0 + T_r0.z;
    T_r0.z = T_r0.z * T_r0.z;
    T_r0.z = 0.04 < T_r0.z ? 1.0 : 0.0;
    T_r0.z = asfloat(asint(T_r0.z) & asint(-1.0));
    T_r1.xyzw = float4(T_r0.x, T_r0.y, T_r0.x, T_r0.y) * float4(0.707106, 0.707106, 480.0, 480.0);
    T_r2.xy = T_r0.xx * float2(0.707106, 480.0) + (-float2(T_r1.y, T_r1.w));
    T_r1.xy = float2(T_r1.y, T_r1.w) + float2(T_r1.x, T_r1.z);
    T_r3.xyzw = t0.Sample(s0, T_r0.xy);
    T_r3.xyzw = float4(T_r3.x, T_r3.y, T_r3.z, T_r3.x) + float4(T_r3.x, T_r3.y, T_r3.z, T_r3.x);
    T_r0.x = 2136.28125 / cb0[4].x;
    T_r0.x = T_r0.x * 0.625;
    T_r0.y = T_r0.x * T_r2.x;
    T_r0.x = T_r0.x * T_r1.x;
    T_r0.xy = cos(T_r0.xx);
    T_r0.x = T_r0.x * 0.25 + 0.5;
    T_r0.x = T_r0.y * 0.25 + T_r0.x;
    T_r0.xyzw = T_r0.zzzz * T_r0.xxxx + T_r3.xyzw;
    T_r0.xyzw = T_r0.xyzw * float4(0.5, 0.5, 0.5, 1.4);
    T_r0.w = round(T_r0.w);
    T_r0.w = T_r0.w * 0.357143;
    T_r1.x = T_r1.y * T_r0.w;
    T_r0.w = T_r2.y * T_r0.w;
    T_r0.w = T_r0.w * 3.15;
    T_r0.w = sin(T_r0.w);
    T_r1.x = T_r1.x * 3.15;
    T_r1.x = sin(T_r1.x);
    T_r1.y = T_r0.x < T_r0.y ? 1.0 : 0.0;
    T_r0.w = T_r1.y != 0 ? T_r1.x : T_r0.w;
    T_o0.xyz = (-T_r0.www) * float3(0.125, 0.125, 0.125) + T_r0.xyz;
    T_o0.w = 1.0;

    return T_o0;
}

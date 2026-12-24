// CameraFilterPack_Drawing_Crosshatch_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_Drawing_Crosshatch_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_CameraFilterPack_Drawing_Crosshatch_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    float4 T_r5;
    T_r0.xyzw = float4(1.0, 1.0, 1.0, 1.0) / float4(cb0[3].x, cb0[3].y, cb0[3].x, cb0[3].y);
    T_r1.xyzw = float4(v0.x, v0.y, v0.x, v0.y) * float4(cb0[4].x, cb0[4].y, cb0[4].x, cb0[4].y) + float4(cb0[4].z, cb0[4].w, cb0[4].z, cb0[4].w);
    T_r2.xyzw = float4(T_r1.z, T_r1.w, T_r1.z, T_r1.w) * float4(cb0[3].x, cb0[3].y, cb0[3].x, cb0[3].y) + float4(-1.0, -1.0, -1.0, 0.0);
    T_r2.xyzw = T_r0.xyzw * T_r2.xyzw;
    T_r3.xyzw = t0.Sample(s0, T_r2.xy);
    T_r2.xyzw = t0.Sample(s0, T_r2.zw);
    T_r2.x = dot(T_r2.xyz, float3(0.2126, 0.7152, 0.0722));
    T_r2.y = dot(T_r3.xyz, float3(0.2126, 0.7152, 0.0722));
    T_r3.xyzw = float4(T_r1.z, T_r1.w, T_r1.z, T_r1.w) * float4(cb0[3].x, cb0[3].y, cb0[3].x, cb0[3].y) + float4(1.0, -1.0, 1.0, 0.0);
    T_r3.xyzw = T_r0.xyzw * T_r3.xyzw;
    T_r4.xyzw = t0.Sample(s0, T_r3.xy);
    T_r3.xyzw = t0.Sample(s0, T_r3.zw);
    T_r2.z = dot(T_r3.xyz, float3(0.2126, 0.7152, 0.0722));
    T_r2.w = dot(T_r4.xyz, float3(0.2126, 0.7152, 0.0722));
    T_r3.x = (-T_r2.w) + (-T_r2.y);
    T_r2.y = T_r2.x * -2.0 + (-T_r2.y);
    T_r2.x = (-T_r2.x) + T_r2.y;
    T_r2.x = T_r2.w + T_r2.x;
    T_r2.x = T_r2.z * 2.0 + T_r2.x;
    T_r4.xyzw = float4(T_r1.z, T_r1.w, T_r1.z, T_r1.w) * float4(cb0[3].x, cb0[3].y, cb0[3].x, cb0[3].y) + float4(1.0, 1.0, 0.0, -1.0);
    T_r4.xyzw = T_r0.xyzw * T_r4.xyzw;
    T_r5.xyzw = t0.Sample(s0, T_r4.xy);
    T_r4.xyzw = t0.Sample(s0, T_r4.zw);
    T_r2.y = dot(T_r4.xyz, float3(0.2126, 0.7152, 0.0722));
    T_r2.z = dot(T_r5.xyz, float3(0.2126, 0.7152, 0.0722));
    T_r2.w = T_r2.z + T_r3.x;
    T_r2.x = T_r2.z + T_r2.x;
    T_r2.y = T_r2.y * -2.0 + T_r2.w;
    T_r3.xyzw = T_r1.xyzw * float4(cb0[3].x, cb0[3].y, cb0[3].x, cb0[3].y) + float4(-1.0, 1.0, 0.0, 1.0);
    T_r0.xyzw = T_r0.xyzw * T_r3.xyzw;
    T_r3.xyzw = t0.Sample(s0, T_r0.xy);
    T_r0.xyzw = t0.Sample(s0, T_r0.zw);
    T_r0.x = dot(T_r0.xyz, float3(0.2126, 0.7152, 0.0722));
    T_r0.y = dot(T_r3.xyz, float3(0.2126, 0.7152, 0.0722));
    T_r0.y = T_r0.y + T_r2.y;
    T_r0.x = T_r0.x * 2.0 + T_r0.y;
    T_r0.x = T_r0.x * T_r0.x;
    T_r0.x = T_r2.x * T_r2.x + T_r0.x;
    T_r0.x = (-T_r0.x) + 1.0;
    T_r0.yz = T_r1.zw * cb0[3].xy;
    T_r0.w = T_r1.z * cb0[3].x + (-T_r0.z);
    T_r0.y = T_r0.z + T_r0.y;
    T_r1.xyzw = t0.Sample(s0, T_r1.zw);
    T_r0.z = T_r0.w * 0.1;
    T_r0.z = round(T_r0.z);
    T_r0.z = (-T_r0.z) * 10.0 + T_r0.w;
    T_r0.z = cb0[2].y >= T_r0.z ? 1.0 : 0.0;
    T_r1.w = min(T_r1.y, T_r1.x);
    T_r1.w = min(T_r1.z, T_r1.w);
    T_r2.x = max(T_r1.y, T_r1.x);
    T_r2.x = max(T_r1.z, T_r2.x);
    T_r1.w = (-T_r1.w) + T_r2.x;
    T_r2.x = 1.0 / T_r2.x;
    T_r2.xyz = T_r1.xyz * T_r2.xxx;
    T_r1.x = dot(T_r1.xyz, float3(0.2126, 0.7152, 0.0722));
    T_r3.xyzw = T_r1.xxxx < float4(0.8, 0.6, 0.3, 0.15) ? 1.0 : 0.0;
    T_r1.x = 0.1 < T_r1.w ? 1.0 : 0.0;
    T_r1.xyz = T_r1.xxx != 0 ? float3(1.0, 1.0, 1.0) : T_r2.xyz;
    T_r2.xyz = T_r1.xyz * float3(0.8, 0.8, 0.8);
    T_r1.w = T_r0.y * 0.1;
    T_r1.w = round(T_r1.w);
    T_r1.w = (-T_r1.w) * 10.0 + T_r0.y;
    T_r0.yw = float2(T_r0.y, T_r0.w) + float2(-5.0, -5.0);
    T_r1.w = cb0[2].y >= T_r1.w ? 1.0 : 0.0;
    T_r2.xyz = T_r1.www != 0 ? float3(1.0, 1.0, 1.0) : T_r2.xyz;
    T_r2.xyz = T_r3.xxx != 0 ? float3(1.0, 1.0, 1.0) : T_r2.xyz;
    T_r4.xyz = T_r1.xyz * float3(0.6, 0.6, 0.6);
    T_r1.xyz = T_r1.xyz * float3(0.3, 0.3, 0.3);
    T_r4.xyz = T_r0.zzz != 0 ? T_r2.xyz : T_r4.xyz;
    T_r2.xyz = T_r3.yyy != 0 ? T_r2.xyz : T_r4.xyz;
    T_r0.z = T_r0.y * 0.1;
    T_r0.z = round(T_r0.z);
    T_r0.y = (-T_r0.z) * 10.0 + T_r0.y;
    T_r0.y = cb0[2].y >= T_r0.y ? 1.0 : 0.0;
    T_r1.xyz = T_r0.yyy != 0 ? T_r2.xyz : T_r1.xyz;
    T_r1.xyz = T_r3.zzz != 0 ? T_r2.xyz : T_r1.xyz;
    T_r0.y = T_r0.w * 0.1;
    T_r0.y = round(T_r0.y);
    T_r0.y = (-T_r0.y) * 10.0 + T_r0.w;
    T_r0.y = cb0[2].y >= T_r0.y ? 1.0 : 0.0;
    T_r0.yzw = T_r0.yyy != 0 ? T_r1.xyz : float3(0.0, 0.0, 0.0);
    T_r0.yzw = T_r3.www != 0 ? T_r1.xyz : T_r0.yzw;
    T_o0.xyz = T_r0.xxx * T_r0.yzw;
    T_o0.w = 1.0;

    return T_o0;
}

// raw_dtoon_01 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_dtoon_01.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[6]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[6]; };

float4 FX_raw_dtoon_01(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    T_r0.xy = v0.xy * cb0[5].xy + cb0[5].zw;
    T_r1.x = T_r0.x;
    T_r1.yzw = cb0[4].xxx * float3(0.001953, 0.001953, 0.001953) + float3(T_r0.y, T_r0.x, T_r0.y);
    T_r2.xyzw = t0.Sample(s0, T_r1.xy);
    T_r3.xyzw = t0.Sample(s0, T_r1.zw);
    T_r0.z = dot(T_r3.xyzw, float4(0.1125, 0.22125, 0.04125, 0.25));
    T_r0.w = dot(T_r2.xyzw, float4(0.1125, 0.22125, 0.04125, 0.25));
    T_r2.w = cb0[4].x * 0.001953 + T_r0.y;
    T_r2.xz = (-cb0[4].xx) * float2(0.001953, 0.001953) + T_r1.xx;
    T_r3.xyzw = t0.Sample(s0, T_r2.zw);
    T_r1.y = dot(T_r3.xyzw, float4(0.1125, 0.22125, 0.04125, 0.25));
    T_r0.w = T_r0.w * 2.0 + T_r1.y;
    T_r0.w = T_r0.z + T_r0.w;
    T_r3.xyw = (-cb0[4].xxx) * float3(0.001953, 0.001953, 0.001953) + float3(T_r0.x, T_r0.y, T_r0.y);
    T_r4.xyzw = t0.Sample(s0, T_r3.xy);
    T_r1.z = dot(T_r4.xyzw, float4(0.1125, 0.22125, 0.04125, 0.25));
    T_r0.w = T_r0.w + (-T_r1.z);
    T_r0.w = (-T_r1.z) * 2.0 + T_r0.w;
    T_r3.z = cb0[4].x * 0.001953 + T_r1.x;
    T_r3.xyzw = t0.Sample(s0, T_r3.zw);
    T_r1.x = dot(T_r3.xyzw, float4(0.1125, 0.22125, 0.04125, 0.25));
    T_r0.w = T_r0.w + (-T_r1.x);
    T_r0.z = T_r0.z + T_r1.x;
    T_r0.w = T_r0.w * T_r0.w;
    T_r2.y = T_r0.y;
    T_r3.xyzw = t0.Sample(s0, T_r0.xy);
    T_r2.xyzw = t0.Sample(s0, T_r2.xy);
    T_r0.x = dot(T_r2.xyzw, float4(0.1125, 0.22125, 0.04125, 0.25));
    T_r0.y = T_r0.x * 2.0 + T_r0.z;
    T_r0.y = (-T_r1.z) + T_r0.y;
    T_r0.x = (-T_r0.x) * 2.0 + T_r0.y;
    T_r0.x = (-T_r1.y) + T_r0.x;
    T_r0.x = T_r0.x * T_r0.x + T_r0.w;
    T_r0.x = 0.04 < T_r0.x ? 1.0 : 0.0;
    T_r0.x = asfloat(asint(T_r0.x) & asint(-1.0));
    T_r0.y = dot(T_r3.xyzw, T_r3.xyzw);
    T_r0.y = rsqrt(T_r0.y);
    T_r0.yzw = T_r0.yyy * T_r3.xyz;
    T_r0.yzw = T_r0.yzw * float3(2.5, 2.5, 2.5);
    T_r0.yzw = log2(T_r0.yzw);
    T_r0.yzw = T_r0.yzw * float3(0.65, 0.65, 0.65);
    T_r0.yzw = exp2(T_r0.yzw);
    T_r0.yzw = T_r0.yzw * float3(5.0, 5.0, 5.0);
    T_r0.yzw = round(T_r0.yzw);
    T_r0.yzw = T_r0.yzw * float3(0.2, 0.2, 0.2);
    T_r0.yzw = log2(T_r0.yzw);
    T_r0.yzw = T_r0.yzw * float3(1.538462, 1.538462, 1.538462);
    T_r0.yzw = exp2(T_r0.yzw);
    T_r0.xyz = T_r0.yzw * cb0[2].yyy + T_r0.xxx;
    T_r0.w = T_r0.z + T_r0.x;
    T_r0.w = T_r0.w * 12.8;
    T_r0.w = T_r0.w < T_r0.y ? 1.0 : 0.0;
    T_r0.xyz = T_r0.www != 0 ? float3(0.0, 0.0, 0.0) : T_r0.xyz;
    T_r0.x = dot(T_r0.xyz, float3(0.2126, 0.7152, 0.0722));
    T_r1.xyzw = T_r0.xxxx * float4(0.9, 0.7, 0.5, 0.75);
    T_r0.yzw = T_r0.xxx * float3(0.25, 0.5, 0.9);
    T_r2.xyzw = float4(0.95, 0.75, 0.5, 0.25) < T_r0.xxxx ? 1.0 : 0.0;
    T_r0.yz = T_r2.ww != 0 ? T_r1.zw : T_r0.yz;
    T_r0.yz = T_r2.zz != 0 ? float2(T_r1.y, T_r1.x) : T_r0.yz;
    T_r0.yz = T_r2.yy != 0 ? float2(T_r0.w, T_r0.x) : T_r0.yz;
    T_o0.xy = T_r2.xx != 0 ? T_r0.xx : T_r0.yz;
    T_o0.z = T_r0.x;
    T_o0.w = 1.0;

    return T_o0;
}

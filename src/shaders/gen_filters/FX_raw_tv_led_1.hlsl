// raw_tv_led_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_tv_led_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[4]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[4]; };

float4 FX_raw_tv_led_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    T_r0.z = 0.0;
    T_r1.y = 0.0;
    T_r0.xw = v0.xy * cb0[3].xy;
    T_r1.xw = float2(T_r0.x, T_r0.w) / cb0[2].zz;
    T_r2.xy = float2(T_r1.x, T_r1.w) >= (-float2(T_r1.x, T_r1.w)) ? 1.0 : 0.0;
    T_r2.zw = frac(abs(float2(T_r1.x, T_r1.w)));
    T_r1.xw = round(float2(T_r1.x, T_r1.w));
    T_r1.xw = float2(T_r1.x, T_r1.w) * cb0[2].zz;
    T_r1.xw = float2(T_r1.x, T_r1.w) / cb0[3].xy;
    T_r3.xyzw = t0.Sample(s0, float2(T_r1.x, T_r1.w));
    T_r1.xw = T_r2.xy != 0 ? T_r2.zw : (-T_r2.zw);
    T_r1.xw = float2(T_r1.x, T_r1.w) * cb0[2].zz;
    T_r2.xyz = float3(cb0[2].x, cb0[2].z, cb0[2].z) * float3(5.6, 0.333333, 0.666667);
    T_r2.yz = T_r1.xx < T_r2.yz ? 1.0 : 0.0;
    T_r0.x = T_r1.w < cb0[2].z ? 1.0 : 0.0;
    T_r0.w = T_r0.w * 6.0 + T_r2.x;
    T_r0.w = sin(T_r0.w);
    T_r0.w = T_r0.w + 1.25;
    T_r0.w = min(T_r0.w, 1.0);
    T_r0.w = T_r0.w * 0.5;
    T_r0.y = T_r3.y;
    T_r1.z = T_r3.z;
    T_r1.yz = T_r2.zz != 0 ? T_r0.yz : T_r1.yz;
    T_r4.yz = float2(0.0, 0.0);
    T_r1.x = 0.0;
    T_r4.x = T_r3.x;
    T_r1.xyz = T_r2.yyy != 0 ? T_r4.xyz : T_r1.xyz;
    T_r0.xyz = asfloat(asint(T_r0.xxx) & asint(T_r1.xyz));
    T_r0.xyz = T_r0.xyz + T_r3.xyz;
    T_r1.xyz = T_r0.xyz + float3(-0.2, -0.2, -0.2);
    T_r0.xyz = T_r0.xyz + (-T_r1.xyz);
    T_o0.xyz = T_r0.www * T_r0.xyz + T_r1.xyz;
    T_o0.w = 1.0;

    return T_o0;
}

// motion_blob04_t —— tools\asm2hlsl.py 从 temp\evidence\shaders\motion_blob04_t.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：SV_POSITION(xyzw) = v0, TEXCOORD0(xy) = v1
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[4]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[4]; };

float4 FX_motion_blob04_t(float4 v1)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    T_r0.xy = v1.xy + cb0[3].xy;
    T_r0.xyzw = t0.Sample(s0, T_r0.xy);
    T_r0.z = dot(T_r0.xy, T_r0.xy);
    T_r1.xyzw = float4(cb0[3].x, cb0[3].y, cb0[3].x, cb0[3].y) * float4(1.0, 0.0, 1.0, -1.0) + float4(v1.x, v1.y, v1.x, v1.y);
    T_r2.xyzw = t0.Sample(s0, T_r1.xy);
    T_r1.xyzw = t0.Sample(s0, T_r1.zw);
    T_r0.w = dot(T_r2.xy, T_r2.xy);
    T_r0.z = T_r0.w < T_r0.z ? 1.0 : 0.0;
    T_r0.xy = T_r0.zz != 0 ? T_r0.xy : T_r2.xy;
    T_r0.z = dot(T_r0.xy, T_r0.xy);
    T_r0.w = dot(T_r1.xy, T_r1.xy);
    T_r0.z = T_r0.w < T_r0.z ? 1.0 : 0.0;
    T_r0.xy = T_r0.zz != 0 ? T_r0.xy : T_r1.xy;
    T_r0.z = dot(T_r0.xy, T_r0.xy);
    T_r1.xyzw = float4(cb0[3].x, cb0[3].y, cb0[3].x, cb0[3].y) * float4(0.0, 1.0, 0.0, -1.0) + float4(v1.x, v1.y, v1.x, v1.y);
    T_r2.xyzw = t0.Sample(s0, T_r1.xy);
    T_r1.xyzw = t0.Sample(s0, T_r1.zw);
    T_r0.w = dot(T_r2.xy, T_r2.xy);
    T_r0.z = T_r0.w < T_r0.z ? 1.0 : 0.0;
    T_r0.xy = T_r0.zz != 0 ? T_r0.xy : T_r2.xy;
    T_r0.z = dot(T_r0.xy, T_r0.xy);
    T_r2.xyzw = t0.Sample(s0, v1.xy);
    T_r0.w = dot(T_r2.xy, T_r2.xy);
    T_r0.z = T_r0.w < T_r0.z ? 1.0 : 0.0;
    T_r0.xy = T_r0.zz != 0 ? T_r0.xy : T_r2.xy;
    T_r0.z = dot(T_r0.xy, T_r0.xy);
    T_r0.w = dot(T_r1.xy, T_r1.xy);
    T_r0.z = T_r0.w < T_r0.z ? 1.0 : 0.0;
    T_r0.xy = T_r0.zz != 0 ? T_r0.xy : T_r1.xy;
    T_r0.z = dot(T_r0.xy, T_r0.xy);
    T_r1.xyzw = float4(cb0[3].x, cb0[3].y, cb0[3].x, cb0[3].y) * float4(-1.0, 1.0, -1.0, 0.0) + float4(v1.x, v1.y, v1.x, v1.y);
    T_r2.xyzw = t0.Sample(s0, T_r1.xy);
    T_r1.xyzw = t0.Sample(s0, T_r1.zw);
    T_r0.w = dot(T_r2.xy, T_r2.xy);
    T_r0.z = T_r0.w < T_r0.z ? 1.0 : 0.0;
    T_r0.xy = T_r0.zz != 0 ? T_r0.xy : T_r2.xy;
    T_r0.z = dot(T_r0.xy, T_r0.xy);
    T_r0.w = dot(T_r1.xy, T_r1.xy);
    T_r0.z = T_r0.w < T_r0.z ? 1.0 : 0.0;
    T_r0.xy = T_r0.zz != 0 ? T_r0.xy : T_r1.xy;
    T_r0.z = dot(T_r0.xy, T_r0.xy);
    T_r1.xy = v1.xy + (-cb0[3].xy);
    T_r1.xyzw = t0.Sample(s0, T_r1.xy);
    T_r0.w = dot(T_r1.xy, T_r1.xy);
    T_r0.z = T_r0.w < T_r0.z ? 1.0 : 0.0;
    T_o0.xy = T_r0.zz != 0 ? T_r0.xy : T_r1.xy;
    T_o0.zw = float2(0.0, 0.0);

    return T_o0;
}

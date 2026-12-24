// motion_blob01_t —— tools\asm2hlsl.py 从 temp\evidence\shaders\motion_blob01_t.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：SV_POSITION(xyzw) = v0, TEXCOORD0(xy) = v1
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[19]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[19]; };

float4 FX_motion_blob01_t(float4 v1)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    T_r0.x = cb0[3].y < 0.0 ? 1.0 : 0.0;
    T_r0.y = (-v1.y) + 1.0;
    T_r0.y = T_r0.x != 0 ? T_r0.y : v1.y;
    T_r0.x = v1.x;
    T_r0.xyzw = t0.Sample(s0, T_r0.xy);
    T_r0.yz = v1.xy * float2(2.0, 2.0) + float2(-1.0, -1.0);
    T_r1.xyz = T_r0.zzz * float3(cb0[15].x, cb0[15].y, cb0[15].w);
    T_r1.xyz = float3(cb0[14].x, cb0[14].y, cb0[14].w) * T_r0.yyy + T_r1.xyz;
    T_r1.xyz = float3(cb0[16].x, cb0[16].y, cb0[16].w) * T_r0.xxx + T_r1.xyz;
    T_r1.xyz = T_r1.xyz + float3(cb0[17].x, cb0[17].y, cb0[17].w);
    T_r0.xw = T_r1.xy / T_r1.zz;
    T_r0.xy = (-float2(T_r0.x, T_r0.w)) + T_r0.yz;
    T_r0.zw = cb0[3].zw * cb0[18].yy;
    T_r0.xy = T_r0.xy * T_r0.zw;
    T_r0.xy = T_r0.xy * float2(0.5, 0.5);
    T_r0.z = dot(T_r0.xy, T_r0.xy);
    T_r0.z = sqrt(T_r0.z);
    T_r0.w = min(T_r0.z, cb0[18].w);
    T_r0.z = T_r0.z + 0.01;
    T_r0.w = max(T_r0.w, 0.5);
    T_r0.xy = T_r0.ww * T_r0.xy;
    T_r0.xy = T_r0.xy / T_r0.zz;
    T_o0.xy = T_r0.xy * cb0[3].xy;
    T_o0.zw = float2(0.0, 0.0);

    return T_o0;
}

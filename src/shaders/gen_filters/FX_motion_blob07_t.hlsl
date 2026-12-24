// motion_blob07_t —— tools\asm2hlsl.py 从 temp\evidence\shaders\motion_blob07_t.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：SV_POSITION(xyzw) = v0, TEXCOORD0(xy) = v1
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[21]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[21]; };

float4 FX_motion_blob07_t(float4 v1)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    T_r0.xy = v1.xy * float2(2.0, 2.0) + float2(-1.0, -1.0);
    T_r1.y = cb0[3].w / cb0[3].z;
    T_r1.x = 1.0;
    T_r0.xy = T_r0.xy * T_r1.xy;
    T_r1.xyzw = float4(cb0[20].x, cb0[20].x, cb0[20].y, cb0[20].y) * float4(0.0, 1.0, 1.0, 0.0);
    T_r1.xy = T_r1.zw + T_r1.xy;
    T_r0.z = (-T_r0.x);
    T_r0.zw = cb0[20].zz * T_r0.yz + T_r1.xy;
    T_r0.xy = cb0[20].ww * T_r0.xy + T_r0.zw;
    T_r0.xy = T_r0.xy * cb0[18].yy;
    T_r0.w = dot(T_r0.xy, T_r0.xy);
    T_r0.z = sqrt(T_r0.w);
    T_r0.w = cb0[18].w < T_r0.z ? 1.0 : 0.0;
    T_r1.x = cb0[18].w / T_r0.z;
    T_r1.xy = T_r0.xy * T_r1.xx;
    T_r1.z = cb0[18].w;
    T_r0.xyz = T_r0.www != 0 ? T_r0.xyz : T_r1.xyz;
    T_r1.xyzw = t0.Sample(s0, v1.xy);
    T_r0.w = cb0[19].x * 2.25;
    T_r0.z = (-cb0[19].x) * 0.25 + T_r0.z;
    T_r0.w = 1.0 / T_r0.w;
    T_r0.z = saturate(T_r0.w * T_r0.z);
    T_r0.w = T_r0.z * -2.0 + 3.0;
    T_r0.z = T_r0.z * T_r0.z;
    T_r0.z = T_r0.z * T_r0.w;
    T_r0.xy = T_r0.zz * T_r0.xy;
    T_r0.xy = T_r0.xy * cb0[3].xy;
    T_r0.xy = T_r0.xy * float2(0.0625, 0.0625);
    T_r2.xyzw = T_r1.xyzw;
    T_r0.z = 0.0;
    for (;;) {   // loop
        T_r0.w = (asint(T_r0.z) >= 16) ? 1.0 : 0.0;
        if (T_r0.w != 0) break;
        T_r0.w = (float)(asint(T_r0.z));
        T_r3.xy = T_r0.ww * T_r0.xy + v1.xy;
        T_r3.xyzw = t0.Sample(s0, T_r3.xy);
        T_r2.xyzw = T_r2.xyzw + T_r3.xyzw;
        T_r0.z = asfloat(asint(T_r0.z) + 1);
    }   // endloop
    T_o0.xyzw = T_r2.xyzw * float4(0.058824, 0.058824, 0.058824, 0.058824);

    return T_o0;
}

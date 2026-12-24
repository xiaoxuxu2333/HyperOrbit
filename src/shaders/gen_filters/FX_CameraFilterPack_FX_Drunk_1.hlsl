// CameraFilterPack_FX_Drunk_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_FX_Drunk_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[8]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[8]; };

float4 FX_CameraFilterPack_FX_Drunk_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    T_r0.x = cb0[2].x * cb0[4].y;
    T_r1.xyzw = T_r0.xxxx * float4(1.2, 1.8, 1.8, 1.2);
    T_r0.x = T_r0.x + T_r0.x;
    T_r0.yz = sin(T_r0.xx);
    T_r1.xyzw = sin(T_r1.xyzw);
    T_r1.xyzw = T_r1.xyzw + float4(1.0, 1.0, 1.0, 1.0);
    T_r2.xyzw = T_r1.xyzw * float4(-0.2, 0.2, 0.075, -0.075) + float4(1.25, 0.85, 0.95, 1.1);
    T_r0.xw = float2(0.0, 0.0);
    T_r0.xyzw = T_r0.xyzw / cb0[3].xxxx;
    T_r1.xy = float2(v0.y, v0.x) * float2(cb0[7].y, cb0[7].x) + float2(cb0[7].w, cb0[7].z);
    T_r0.xyzw = T_r0.xyzw + float4(T_r1.y, T_r1.x, T_r1.y, T_r1.x);
    T_r3.xyzw = T_r0.xyzw >= (-T_r0.xyzw) ? 1.0 : 0.0;
    T_r0.xyzw = frac(abs(T_r0.xyzw));
    T_r0.xyzw = T_r3.xyzw != 0 ? T_r0.xyzw : (-T_r0.xyzw);
    T_r0.xyzw = log2(T_r0.xyzw);
    T_r0.xyzw = T_r0.xyzw * T_r2.xyzw;
    T_r0.xyzw = exp2(T_r0.xyzw);
    T_r0.xyzw = (-float4(T_r1.y, T_r1.x, T_r1.y, T_r1.x)) + T_r0.xyzw;
    T_r0.xyzw = cb0[4].zzzz * T_r0.xyzw + float4(T_r1.y, T_r1.x, T_r1.y, T_r1.x);
    T_r2.xyzw = t0.Sample(s0, T_r0.xy);
    T_r0.x = T_r0.x * T_r2.x;
    T_r0.y = cb0[4].w * cb0[5].y;
    T_r0.x = T_r0.y * T_r0.x;
    T_r3.xy = T_r0.xx * float2(0.5, 0.5) + T_r0.zw;
    T_r0.x = T_r0.x * 0.5;
    T_r3.xyzw = t0.Sample(s0, T_r3.xy);
    T_r0.w = T_r2.x * T_r3.y;
    T_r3.xyzw = (-T_r2.xyzw) + T_r3.xyzw;
    T_r0.z = T_r0.z * T_r0.w;
    T_r0.y = T_r0.y * T_r0.z;
    T_r0.x = T_r0.y * 0.5 + T_r0.x;
    T_r0.yz = T_r1.xy + cb0[2].xx;
    T_r0.zw = T_r0.zz * float2(10.0, 30.0);
    T_r4.xyzw = T_r0.yyyy * float4(4.0, 8.0, 40.0, 5.0);
    T_r4.xyzw = sin(T_r4.xyzw);
    T_r0.yz = sin(T_r0.zz);
    T_r0.y = T_r0.y * 0.01;
    T_r0.y = T_r4.w * 0.05 + T_r0.y;
    T_r0.y = T_r0.z * 0.004 + T_r0.y;
    T_r0.z = cb0[5].y * cb0[5].x;
    T_r1.y = T_r0.z * T_r0.y + T_r1.y;
    T_r0.yw = T_r4.xy * float2(0.0266, 0.003);
    T_r0.y = T_r0.w + T_r0.y;
    T_r0.y = T_r4.z * 0.0025 + T_r0.y;
    T_r1.z = T_r0.z * T_r0.y + T_r1.x;
    T_r0.xy = T_r0.xx + T_r1.yz;
    T_r0.xyzw = t0.Sample(s0, T_r0.xy);
    T_r1.x = cb0[5].z + -0.2;
    T_r1.x = T_r1.w * 0.2 + T_r1.x;
    T_r2.xyzw = T_r1.xxxx * T_r3.xyzw + T_r2.xyzw;
    T_r3.xyzw = T_r0.xyzw + (-T_r2.xyzw);
    T_r2.xyzw = T_r3.xyzw * float4(0.6, 0.6, 0.6, 0.6) + T_r2.xyzw;
    T_r1.xw = T_r2.yz + (-cb0[5].ww);
    T_r1.yz = (-float2(T_r1.x, T_r1.w)) + T_r1.yz;
    T_r2.yz = T_r1.yz * float2(0.4, 0.4) + float2(T_r1.x, T_r1.w);
    T_r1.xyzw = (-T_r0.xyzw) + T_r2.xyzw;
    T_r0.xyzw = cb0[5].yyyy * T_r1.xyzw + T_r0.xyzw;
    T_o0.xyz = T_r0.xyz + cb0[6].xyz;
    T_o0.w = T_r0.w;

    return T_o0;
}

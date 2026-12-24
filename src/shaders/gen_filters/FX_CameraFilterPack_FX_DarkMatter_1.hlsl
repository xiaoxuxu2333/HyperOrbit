// CameraFilterPack_FX_DarkMatter_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_FX_DarkMatter_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[6]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[6]; };

float4 FX_CameraFilterPack_FX_DarkMatter_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    T_r0.xy = v0.xy * cb0[5].xy + cb0[5].zw;
    T_r1.x = (-cb0[2].w);
    T_r1.y = (-cb0[3].x);
    T_r0.zw = T_r0.xy + T_r1.xy;
    T_r0.zw = T_r0.zw / cb0[3].yy;
    T_r1.xy = float2(1.0, 0.0);
    for (;;) {   // loop
        T_r1.z = T_r1.y >= 10.0 ? 1.0 : 0.0;
        if (T_r1.z != 0) break;
        T_r1.z = cb0[2].x * cb0[2].y + T_r1.y;
        T_r1.w = T_r1.y * 0.25;
        T_r2.x = sin(T_r1.z);
        T_r2.yz = T_r1.zz * float2(1.52, 1.1);
        T_r2.zw = cos(T_r2.yy);
        T_r3.x = T_r2.z * T_r2.x;
        T_r1.z = sin(T_r2.y);
        T_r3.y = T_r1.z * T_r2.w;
        T_r2.xy = T_r0.zw + (-T_r3.xy);
        T_r1.z = dot(T_r2.xy, T_r2.xy);
        T_r1.z = sqrt(T_r1.z);
        T_r1.z = T_r1.z * -3.770697;
        T_r1.z = exp2(T_r1.z);
        T_r1.w = sin(T_r1.w);
        T_r1.z = T_r1.z * T_r1.w + 1.0;
        T_r1.z = T_r1.x * T_r1.z;
        T_r1.x = T_r1.z * 0.85;
        T_r1.y = T_r1.y + 1.0;
    }   // endloop
    T_r0.z = T_r1.x * cb0[2].z;
    T_r0.z = T_r0.z * 0.3;
    T_r0.w = cb0[2].z * -0.06 + T_r0.z;
    T_r0.xy = T_r0.ww + T_r0.xy;
    T_r1.xyzw = t0.Sample(s0, T_r0.xy);
    T_o0.xyzw = (-T_r0.zzzz) * cb0[3].zzzz + T_r1.xyzw;

    return T_o0;
}

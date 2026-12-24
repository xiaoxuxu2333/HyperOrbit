// raw_color_switching_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_color_switching_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_raw_color_switching_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    T_r0.xy = v0.xy * cb0[4].xy + cb0[4].zw;
    T_r1.xyzw = cb0[2].yyyy == float4(0.0, 1.0, 2.0, 3.0) ? 1.0 : 0.0;
    if (T_r1.x != 0) {   // if_nz
        T_r2.xyzw = t0.Sample(s0, T_r0.xy);
    } else {
        T_r2.xyz = float3(1.0, 1.0, 1.0);
    }   // endif
    if (T_r1.y != 0) {   // if_nz
        T_r2.xyzw = t0.Sample(s0, T_r0.xy);
    }   // endif
    if (T_r1.z != 0) {   // if_nz
        T_r2.xyzw = t0.Sample(s0, T_r0.xy);
    }   // endif
    if (T_r1.w != 0) {   // if_nz
        T_r2.xyzw = t0.Sample(s0, T_r0.xy);
    }   // endif
    T_r0.zw = cb0[2].yy == float2(4.0, 5.0) ? 1.0 : 0.0;
    if (T_r0.z != 0) {   // if_nz
        T_r2.xyzw = t0.Sample(s0, T_r0.xy);
    }   // endif
    if (T_r0.w != 0) {   // if_nz
        T_r2.xyzw = t0.Sample(s0, T_r0.xy);
    }   // endif
    T_o0.xyz = T_r2.xyz;
    T_o0.w = 1.0;

    return T_o0;
}

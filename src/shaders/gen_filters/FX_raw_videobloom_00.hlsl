// raw_videobloom_00 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_videobloom_00.asm 自动导出（vs_4_0）
// **未经人工核对**：这是**顶点着色器**，接入管线前必须逐行对照 asm 与真值截图。
// 输入：POSITION0(xyzw) = v0, TEXCOORD0(xy) = v1
// 输出：SV_POSITION(xyzw) = o0, TEXCOORD0(xy) = o1, TEXCOORD1(zw) = o1, TEXCOORD2(xy) = o2, TEXCOORD3(zw) = o2, TEXCOORD4(xy) = o3
// 常量缓冲：float4 cb0[4], float4 cb1[4], float4 cb2[21]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：无
cbuffer CB0 : register(b0) { float4 cb0[4]; };
cbuffer CB1 : register(b1) { float4 cb1[4]; };
cbuffer CB2 : register(b2) { float4 cb2[21]; };

struct VSIn {
    float4 v0 : POSITION0;   // mask xyzw
    float4 v1 : TEXCOORD0;   // mask xy
};

struct VSOut {
    float4 o0 : SV_POSITION;   // 源 o0，mask xyzw
    float2 o1_TEXCOORD0 : TEXCOORD0;   // 源 o1，mask xy
    float2 o1_TEXCOORD1 : TEXCOORD1;   // 源 o1，mask zw
    float2 o2_TEXCOORD2 : TEXCOORD2;   // 源 o2，mask xy
    float2 o2_TEXCOORD3 : TEXCOORD3;   // 源 o2，mask zw
    float2 o3 : TEXCOORD4;   // 源 o3，mask xy
};

VSOut FX_raw_videobloom_00(VSIn i)
{
    float4 T_v0 = i.v0;
    float4 T_v1 = i.v1;
    float4 T_o0;
    float4 T_o1;
    float4 T_o2;
    float4 T_o3;
    float4 T_r0;
    float4 T_r1;
    T_r0.xyzw = T_v0.yyyy * cb1[1].xyzw;
    T_r0.xyzw = cb1[0].xyzw * T_v0.xxxx + T_r0.xyzw;
    T_r0.xyzw = cb1[2].xyzw * T_v0.zzzz + T_r0.xyzw;
    T_r0.xyzw = T_r0.xyzw + cb1[3].xyzw;
    T_r1.xyzw = T_r0.yyyy * cb2[18].xyzw;
    T_r1.xyzw = cb2[17].xyzw * T_r0.xxxx + T_r1.xyzw;
    T_r1.xyzw = cb2[19].xyzw * T_r0.zzzz + T_r1.xyzw;
    T_o0.xyzw = cb2[20].xyzw * T_r0.wwww + T_r1.xyzw;
    T_o1.zw = cb0[2].xy * cb0[3].xy + T_v1.xy;
    T_o1.xy = T_v1.xy;
    T_o2.xy = (-cb0[2].xy) * cb0[3].xy + T_v1.xy;
    T_o2.zw = cb0[2].xy * cb0[3].zw + T_v1.xy;
    T_o3.xy = (-cb0[2].xy) * cb0[3].zw + T_v1.xy;

    VSOut o;
    o.o0 = T_o0.xyzw;
    o.o1_TEXCOORD0 = T_o1.xy;
    o.o1_TEXCOORD1 = T_o1.zw;
    o.o2_TEXCOORD2 = T_o2.xy;
    o.o2_TEXCOORD3 = T_o2.zw;
    o.o3 = T_o3.xy;
    return o;
}

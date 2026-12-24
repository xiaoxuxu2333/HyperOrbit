// raw_floorsprite_vs —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_floorsprite_vs.asm 自动导出（vs_4_0）
// **未经人工核对**：这是**顶点着色器**，接入管线前必须逐行对照 asm 与真值截图。
// 输入：POSITION0(xyzw) = v0, COLOR0(xyzw) = v1, TEXCOORD0(xy) = v2
// 输出：SV_POSITION(xyzw) = o0, COLOR0(xyzw) = o1, TEXCOORD0(xy) = o2
// 常量缓冲：float4 cb0[3], float4 cb1[4], float4 cb2[21]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：无
cbuffer CB0 : register(b0) { float4 cb0[3]; };
cbuffer CB1 : register(b1) { float4 cb1[4]; };
cbuffer CB2 : register(b2) { float4 cb2[21]; };

struct VSIn {
    float4 v0 : POSITION0;   // mask xyzw
    float4 v1 : COLOR0;   // mask xyzw
    float4 v2 : TEXCOORD0;   // mask xy
};

struct VSOut {
    float4 o0 : SV_POSITION;   // 源 o0，mask xyzw
    float4 o1 : COLOR0;   // 源 o1，mask xyzw
    float2 o2 : TEXCOORD0;   // 源 o2，mask xy
};

VSOut FX_raw_floorsprite_vs(VSIn i)
{
    float4 T_v0 = i.v0;
    float4 T_v1 = i.v1;
    float4 T_v2 = i.v2;
    float4 T_o0;
    float4 T_o1;
    float4 T_o2;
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
    T_o1.xyzw = T_v1.xyzw * cb0[2].xyzw;
    T_o2.xy = T_v2.xy;

    VSOut o;
    o.o0 = T_o0.xyzw;
    o.o1 = T_o1.xyzw;
    o.o2 = T_o2.xy;
    return o;
}

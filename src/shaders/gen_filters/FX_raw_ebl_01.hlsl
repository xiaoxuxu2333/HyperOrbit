// raw_ebl_01 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_ebl_01.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_raw_ebl_01(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    float4 T_r5;
    float4 T_x0[25];   // dcl_indexableTemp
    T_r0.xy = v0.xy * cb0[4].xy + cb0[4].zw;
    T_x0[0].x = -1.0;
    T_x0[1].x = -1.0;
    T_x0[2].x = -1.0;
    T_x0[3].x = -1.0;
    T_x0[4].x = -1.0;
    T_x0[5].x = -1.0;
    T_x0[6].x = -1.0;
    T_x0[7].x = -1.0;
    T_x0[8].x = -1.0;
    T_x0[9].x = -1.0;
    T_x0[10].x = -1.0;
    T_x0[11].x = -1.0;
    T_x0[13].x = -1.0;
    T_x0[14].x = -1.0;
    T_x0[15].x = -1.0;
    T_x0[16].x = -1.0;
    T_x0[17].x = -1.0;
    T_x0[18].x = -1.0;
    T_x0[19].x = -1.0;
    T_x0[20].x = -1.0;
    T_x0[21].x = -1.0;
    T_x0[22].x = -1.0;
    T_x0[23].x = -1.0;
    T_x0[24].x = -1.0;
    T_x0[12].x = 24.0;
    T_r1.xyzw = float4(0.0, 0.0, 0.0, 0.0);
    T_r0.z = 0.0;
    for (;;) {   // loop
        T_r0.w = (asint(T_r0.z) >= 5) ? 1.0 : 0.0;
        if (T_r0.w != 0) break;
        T_r2.xy = asfloat(asint(T_r0.zz) + int2(-2, 1));
        T_r3.x = (float)(asint(T_r2.x));
        T_r4.xyzw = T_r1.xyzw;
        T_r2.x = 0.0;
        for (;;) {   // loop
            T_r0.w = (asint(T_r2.x) >= 5) ? 1.0 : 0.0;
            if (T_r0.w != 0) break;
            T_r0.w = asfloat(asint(T_r0.z) * 5 + asint(T_r2.x));
            T_r0.w = T_x0[asint(T_r0.w) + 0].x;
            T_r2.xz = asfloat(asint(T_r2.xx) + int2(1, -2));
            T_r3.y = (float)(asint(T_r2.z));
            T_r2.zw = T_r3.xy * float2(0.01, 0.01) + T_r0.xy;
            T_r5.xyzw = t0.Sample(s0, T_r2.zw);
            T_r4.xyzw = T_r0.wwww * T_r5.xyzw + T_r4.xyzw;
        }   // endloop
        T_r1.xyzw = T_r4.xyzw;
        T_r0.z = T_r2.y;
    }   // endloop
    T_r0.x = T_r1.y + T_r1.x;
    T_r0.x = T_r1.z + T_r0.x;
    T_r0.x = T_r0.x < 2.4 ? 1.0 : 0.0;
    T_o0.xyzw = T_r0.xxxx != 0 ? float4(0.0, 0.0, 0.0, 0.0) : T_r1.xyzw;

    return T_o0;
}

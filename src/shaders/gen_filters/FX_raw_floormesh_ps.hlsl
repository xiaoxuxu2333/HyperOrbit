// raw_floormesh_ps —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_floormesh_ps.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：SV_POSITION(xyzw) = v0, COLOR0(xyzw) = v1, TEXCOORD0(xy) = v2, TEXCOORD1(zw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[15]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0, t1/s2, t2/s1, t3/s3, t4/s4
Texture2D t0 : register(t0);
Texture2D t1 : register(t1);
Texture2D t2 : register(t2);
Texture2D t3 : register(t3);
Texture2D t4 : register(t4);
SamplerState s0 : register(s0);
SamplerState s1 : register(s1);
SamplerState s2 : register(s2);
SamplerState s3 : register(s3);
SamplerState s4 : register(s4);
cbuffer CB0 : register(b0) { float4 cb0[15]; };

float4 FX_raw_floormesh_ps(float4 v1, float4 v2)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    float4 T_r5;
    T_r0.x = 1.0 < v2.y ? 1.0 : 0.0;
    if (T_r0.x != 0) {   // if_nz
        T_r0.x = (-v2.y) + 2.0;
        T_r0.x = log2(T_r0.x);
        T_r0.x = T_r0.x * 1.3;
        T_r0.x = exp2(T_r0.x);
        T_r1.xyz = cb0[5].xyz * cb0[7].xyz;
        T_r1.w = 1.0;
        T_r0.xyzw = T_r0.xxxx * T_r1.xyzw;
        T_r0.xyzw = T_r0.xyzw * cb0[7].wwww;
        T_r0.xyzw = T_r0.xyzw * cb0[10].yyyy;
        T_r1.x = (float)(asint(cb0[12].y));
        T_r0.xyzw = T_r0.xyzw * T_r1.xxxx;
        T_o0.xyzw = T_r0.xyzw * v1.wwww;
    }   // endif
    T_r0.xy = cb0[14].ww != 0 ? float2(0.5, 0.5) : cb0[2].zw;
    T_r1.xyz = cb0[14].www != 0 ? float3(0.0, 0.0, 0.0) : cb0[11].xyz;
    T_r0.z = cb0[14].w != 0 ? 1.0 : cb0[12].z;
    T_r0.w = T_r1.z * 3.141529;
    T_r2.x = sin(T_r0.w);
    T_r3.x = cos(T_r0.w);
    T_r1.zw = T_r2.xx * float2(v2.w, v2.z);
    T_r2.x = v2.z * T_r3.x + (-T_r1.z);
    T_r2.y = v2.w * T_r3.x + T_r1.w;
    T_r0.xy = T_r0.xy + T_r1.xy;
    T_r0.zw = T_r2.xy / T_r0.zz;
    T_r1.xy = T_r0.xy + T_r0.zw;
    T_r1.z = T_r1.y * cb0[14].x;
    T_r0.z = cb0[12].w < v2.y ? 1.0 : 0.0;
    T_r0.w = (asint(cb0[13].x) != 0) ? 1.0 : 0.0;
    T_r0.z = asfloat(asint(T_r0.w) | asint(T_r0.z));
    if (T_r0.z != 0) {   // if_nz
        T_r2.xyzw = t0.Sample(s0, v2.xy);
        T_r2.xyzw = T_r2.xyzw * cb0[4].xyzw;
    } else {
        T_r2.xyzw = float4(1.0, 1.0, 1.0, 1.0);
    }   // endif
    T_r3.xyz = T_r2.xyz * cb0[13].zzz;
    T_r0.zw = v2.zw / cb0[13].ww;
    T_r0.xy = T_r0.xy + T_r0.zw;
    T_r0.xyzw = t1.Sample(s2, T_r0.xy);
    T_r0.x = T_r0.x * cb0[13].y;
    T_r0.y = T_r0.x * T_r0.x;
    T_r0.xyz = T_r0.yyy * T_r0.xxx + T_r3.xyz;
    T_r2.xyz = min(T_r0.xyz, float3(1.0, 1.0, 1.0));
    T_r0.xyzw = t2.Sample(s1, float2(T_r1.x, T_r1.z));
    T_r1.xyzw = T_r0.xyzw * v1.xyzw;
    T_r0.x = (-T_r0.w) * v1.w + 1.0;
    T_r0.w = cb0[9].w * T_r0.x + T_r1.w;
    T_r1.w = (-cb0[9].w) + 1.0;
    T_r1.xyz = T_r1.www * T_r1.xyz;
    T_r0.xyz = cb0[9].xyz * cb0[9].www + T_r1.xyz;
    T_r0.xyzw = T_r2.xyzw * T_r0.xyzw;
    T_r1.x = (float)(asint(cb0[12].y));
    T_r1.y = T_r0.w * T_r1.x;
    T_r2.x = sin(cb0[12].x);
    T_r3.x = cos(cb0[12].x);
    T_r1.zw = T_r2.xx * float2(v2.w, v2.z);
    T_r2.y = v2.z * T_r3.x + (-T_r1.z);
    T_r2.z = v2.w * T_r3.x + T_r1.w;
    T_r1.zw = T_r2.yz / cb0[14].yy;
    T_r2.yz = T_r1.zw + float2(0.5, 0.5);
    T_r1.z = (-T_r2.y) + 1.0;
    T_r2.w = (float)(asint(cb0[14].z));
    T_r1.z = (-T_r2.y) + T_r1.z;
    T_r2.x = T_r2.w * T_r1.z + T_r2.y;
    T_r1.z = T_r2.x + -0.5;
    T_r1.zw = float2(0.5, 0.5) < abs(T_r1.zw) ? 1.0 : 0.0;
    T_r1.z = asfloat(asint(T_r1.w) | asint(T_r1.z));
    T_r3.xyzw = t3.Sample(s3, float2(T_r2.x, T_r2.z));
    T_r3.xyzw = T_r3.xyzw * cb0[8].xyzw;
    T_r1.z = T_r1.z != 0 ? 0.0 : 1.0;
    T_r4.xyzw = T_r1.zzzz * T_r3.xyzw;
    T_r2.xyzw = t4.Sample(s4, float2(T_r2.x, T_r2.z));
    T_r5.xyzw = T_r1.zzzz * T_r2.xyzw;
    T_r1.w = (-T_r2.w) * T_r1.z + 1.0;
    T_r1.w = T_r4.w * T_r1.w + T_r5.w;
    T_r1.z = (-T_r3.w) * T_r1.z + 1.0;
    T_r2.xyz = T_r1.zzz * T_r5.xyz;
    T_r2.xyz = T_r4.xyz * T_r4.www + T_r2.xyz;
    T_r0.w = (-T_r0.w) * T_r1.x + 1.0;
    T_r0.w = T_r1.w * T_r0.w + T_r1.y;
    T_r1.x = (-T_r1.w) + 1.0;
    T_r0.xyz = T_r0.xyz * T_r1.xxx;
    T_r0.xyz = T_r2.xyz * T_r1.www + T_r0.xyz;
    T_r1.x = v1.w * cb0[10].y;
    T_r0.w = T_r0.w * T_r1.x;
    T_r1.xyz = (-T_r0.xyz) + float3(1.0, 1.0, 1.0);
    T_r0.xyz = cb0[10].xxx * T_r1.xyz + T_r0.xyz;
    T_o0.xyz = T_r0.www * T_r0.xyz;
    T_o0.w = T_r0.w;

    return T_o0;
}

// FXTVVideo3D（6.583）：legacy SetFilter "Weird3D" → CameraFilterPackLegacy_TV_Video3D。
//   真值：
//     · 组件 IL temp\evidence\il_3left.txt（TYPE .CameraFilterPackLegacy_TV_Video3D）：字段只有
//       SCShader / TimeX(.ctor 1) / SCMaterial；OnRenderImage 只 SetFloat("_TimeX") +
//       SetVector("_ScreenResolution", src.width, src.height, 0, 0)。
//     · PS temp\evidence\ex_3left\camerafilterpacklegacy_tv_video3d_1.asm（1980 B）**通篇没有 cb0[*]**
//       —— 所有常量都是立即数 ⇒ `_TimeX` / `_Distortion` / `_ScreenResolution` 全被编译优化掉。
//       所以本支是**纯静态**的：关掉就完全没有，打开就固定不变，连时间都不吃。
//     · 算法：uv 量化到 1/500 网格 → 沿列向上 80 步扫（`movc` 不 break，后满足者覆盖前者）
//       → 用留下的坐标采主色 + 上下左右 4 邻求梯度 → 法线化后取 (nx,nz)·(0.7071,−0.7071) 当增益
//       → 最后一次「水平位置暗角」混合。视觉上是「CRT 竖条 + 边缘发亮 + 中心提亮」。
//   ⚠ 代价：80 步 × 每步 1 次 SceneColAt（内部 2 次采样）+ 4 邻 ≈ 每像素 170 次纹理采样，
//     是本项目最重的一支；只在 w3d_on 时才进这段，不进不花钱。
#include "filters/filter_temps.h"

namespace ho::filters {

void apply_FXTVVideo3D(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;

    if (fe.enabled) {
        out.w3d_on = true;
        out.filter_val[fe.filter_id] = 1.0f;
    } else {
        out.w3d_on = false;
        out.filter_val[fe.filter_id] = 0.0f;
    }
    return;
}

}  // namespace ho::filters

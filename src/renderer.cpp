// ===========================================================================
// HyperOrbit renderer — 纯文本拆分（方案 A），不改编译模型、不改渲染语义。
// 本文件只保留装配顺序：真正的代码在 renderer_parts\*.inl，shader 原文在 shaders\*.hlsl。
//
// 装配顺序 == 原 renderer.cpp 的代码顺序，不可调整：
//   header   头文件 / 匿名 namespace / 帧常量 / shader 变量声明 / 常量表
//   core     mip、并行线程池、自动播放取值、init/PSO/根签名/场景 RT
//   textures 贴图解码与上传、文字纹理、内置精灵
//   decos    装饰预载与装饰/轨道贴图上传
//   tiles    概览贴图、block_avgs
//   buffers  上传 buffer / 砖缓存 / 容量 / resize
//   hud      判定窗口与评级
//   render   render() 主体（单函数，未拆）
//   diagnostics 读回、Bloom 读回、render_and_capture、shutdown
// ===========================================================================
#include "renderer_parts/header.inl"
#include "renderer_parts/core.inl"
#include "renderer_parts/textures.inl"
#include "renderer_parts/video.inl"
#include "renderer_parts/decos.inl"
#include "renderer_parts/tiles.inl"
#include "renderer_parts/buffers.inl"
#include "renderer_parts/hud.inl"
#include "renderer_parts/render.inl"
#include "renderer_parts/diagnostics.inl"

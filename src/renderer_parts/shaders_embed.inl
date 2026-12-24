// renderer_parts/shaders_embed.inl — 仅由 renderer.cpp 单 TU 引入的嵌入式 shader 源码与预编译 DXBC
namespace {

const char* SHADER_SRC =
#include "../shaders/gen/floor_src.h"
;

const char* POST_SHADER_SRC =
#include "../shaders/gen/post_src.h"
;

// PostPS 预编译 dxbc（fxc /Od，构建期离线生成）；运行时跳过 D3DCompile，免现场编译耗时。
#include "../shaders/gen/post_ps_dxbc.h"


const char* HOLD_SHADER_SRC =
#include "../shaders/gen/hold_src.h"
;


const char* SPRITE_SHADER_SRC =
#include "../shaders/gen/sprite_src.h"
;


const char* SPRITE_INST_SHADER_SRC =
#include "../shaders/gen/sprite_inst_src.h"
;


} // namespace

// 嵌入素材/工具的运行时释放与查找层。
//
// exe 里以 RCDATA("ASSETPAK") 形式带一份 assets.pak（见 tools/pack_assets.py），
// 启动时按 pak 内容哈希解到 %LOCALAPPDATA%\HyperOrbit\runtime\p<sha>\ 下，
// 之后 assets/sprites、assets/textures、assets/hitsounds、assets/lang 优先命中该目录，
// 再退回 exe 旁边的 assets\ 与 D:\HyperOrbit\assets（开发机布局）。
#pragma once

#include <string>
#include <vector>

namespace assets {

// 只做一次：定位 exe 目录、释放嵌入包、建立查找根。可重复调用。
void init();

// 每个元素都是「含 assets\ 子目录」的根，按优先级从高到低。
const std::vector<std::wstring>& roots();

// rel 形如 L"sprites\\tile.png" / L"textures\\cfp_rain.png"；找不到返回空串。
std::wstring find_rel(const wchar_t* rel);

// 内置精灵根（…\assets\sprites）；找不到返回空串。
std::wstring sprite_root();

// 可执行工具（ffmpeg.exe / ffprobe.exe）：先找释放目录，再找 exe 旁边，最后按 PATH 原名返回。
std::wstring find_tool(const wchar_t* exe_name);

// 本次运行使用的释放目录（无嵌入包时为空串）。
const std::wstring& runtime_dir();

}  // namespace assets

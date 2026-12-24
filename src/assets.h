// 嵌入素材/工具的运行时释放与查找层。
//
// exe 里以 RCDATA("ASSETPAK") 形式带一份 assets.pak（见 tools/pack_assets.py），
// 启动时按 pak 包头内置哈希解到 %LOCALAPPDATA%\HyperOrbit\runtime\p<hash64>\ 下，
// 查找根按优先级为：exe_dir\..（开发目录）→ exe_dir（便携发布旁置）→ 嵌入包释放目录 → D:\HyperOrbit。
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

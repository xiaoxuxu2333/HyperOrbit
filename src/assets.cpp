// assets.cpp — 贴图/命中音采样/ffmpeg 嵌入资源的加载入口（assets.h 的实现侧）。
#include "assets.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>

namespace assets {
namespace {

std::wstring g_exe_dir;
std::wstring g_runtime;
std::vector<std::wstring> g_roots;
bool g_inited = false;

std::wstring widen(const char* s) {
    if (!s || !*s) return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    if (n <= 1) return std::wstring();
    std::wstring w(static_cast<size_t>(n) - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s, -1, w.data(), n);
    return w;
}

std::wstring exe_dir_of_self() {
    wchar_t buf[MAX_PATH * 2] = {};
    DWORD n = GetModuleFileNameW(nullptr, buf, static_cast<DWORD>(std::size(buf)));
    if (n == 0) return L".";
    std::wstring p(buf, n);
    size_t slash = p.find_last_of(L"\\/");
    return slash == std::wstring::npos ? std::wstring(L".") : p.substr(0, slash);
}

bool file_exists(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

bool dir_exists(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

void make_dirs(const std::wstring& path) {
    std::wstring cur;
    for (size_t i = 0; i < path.size(); ++i) {
        cur.push_back(path[i]);
        if (path[i] == L'\\' || path[i] == L'/') {
            if (cur.size() > 3) CreateDirectoryW(cur.c_str(), nullptr);
        }
    }
    CreateDirectoryW(path.c_str(), nullptr);
}

bool write_file_atomic(const std::wstring& path, const uint8_t* data, size_t size) {
    std::wstring tmp = path + L".tmp." + std::to_wstring(GetCurrentProcessId());
    HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    size_t off = 0;
    bool ok = true;
    while (off < size) {
        DWORD chunk = static_cast<DWORD>(size - off > 1u << 20 ? 1u << 20 : size - off);
        DWORD wrote = 0;
        if (!WriteFile(h, data + off, chunk, &wrote, nullptr) || wrote == 0) { ok = false; break; }
        off += wrote;
    }
    CloseHandle(h);
    if (!ok) {
        DeleteFileW(tmp.c_str());
        return false;
    }
    if (!MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileW(tmp.c_str());
        return false;
    }
    return true;
}

const uint8_t* pak_data(size_t* out_size) {
    HRSRC r = FindResourceW(nullptr, L"ASSETPAK", MAKEINTRESOURCEW(10) /* RT_RCDATA */);
    if (!r) return nullptr;
    HGLOBAL g = LoadResource(nullptr, r);
    if (!g) return nullptr;
    void* p = LockResource(g);
    DWORD n = SizeofResource(nullptr, r);
    if (!p || n < 20) return nullptr;
    *out_size = n;
    return static_cast<const uint8_t*>(p);
}

struct Rec {
    std::wstring name;
    uint64_t off = 0;
    uint32_t size = 0;
};

// pak 里的条目名用 '/'；sprites|x → <root>\assets\x，tools\x → <root>\tools\x
std::wstring entry_target(const std::wstring& name) {
    std::wstring w = name;
    for (auto& c : w) if (c == L'/') c = L'\\';
    if (w.rfind(L"tools\\", 0) == 0) return w;
    return L"assets\\" + w;
}

void extract(const uint8_t* d, size_t n, const std::wstring& root) {
    if (n < 20 || std::memcmp(d, "HORBPAK2", 8) != 0) return;
    uint32_t count = 0;
    std::memcpy(&count, d + 16, 4);
    size_t pos = 20;
    std::vector<Rec> recs;
    recs.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        if (pos + 2 > n) return;
        uint16_t nl = 0;
        std::memcpy(&nl, d + pos, 2);
        pos += 2;
        if (pos + nl + 12 > n) return;
        Rec r;
        r.name = widen(std::string(reinterpret_cast<const char*>(d + pos), nl).c_str());
        pos += nl;
        std::memcpy(&r.off, d + pos, 8);
        std::memcpy(&r.size, d + pos + 8, 4);
        pos += 12;
        if (r.off + r.size > n) return;
        recs.push_back(std::move(r));
    }
    for (const Rec& r : recs) {
        if (r.name.empty()) continue;
        std::wstring target = root + L"\\" + entry_target(r.name);
        if (file_exists(target)) {
            WIN32_FILE_ATTRIBUTE_DATA fad{};
            if (GetFileAttributesExW(target.c_str(), GetFileExInfoStandard, &fad) &&
                fad.nFileSizeLow == r.size && fad.nFileSizeHigh == 0)
                continue;
        }
        size_t slash = target.find_last_of(L'\\');
        if (slash != std::wstring::npos) make_dirs(target.substr(0, slash));
        write_file_atomic(target, d + r.off, r.size);
    }
}

void remove_tree(const std::wstring& dir) {
    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (std::wcscmp(fd.cFileName, L".") == 0 || std::wcscmp(fd.cFileName, L"..") == 0) continue;
        std::wstring child = dir + L"\\" + fd.cFileName;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            remove_tree(child);
            RemoveDirectoryW(child.c_str());
        } else {
            DeleteFileW(child.c_str());
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    RemoveDirectoryW(dir.c_str());
}

void cleanup_old_runtimes(const std::wstring& runtime_parent, const std::wstring& keep_tag) {
    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileW((runtime_parent + L"\\p*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
        if (keep_tag == fd.cFileName) continue;
        remove_tree(runtime_parent + L"\\" + fd.cFileName);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

}  // namespace

void init() {
    if (g_inited) return;
    g_inited = true;
    g_exe_dir = exe_dir_of_self();

    size_t n = 0;
    if (const uint8_t* pak = pak_data(&n); pak && std::memcmp(pak, "HORBPAK2", 8) == 0) {
        wchar_t base[MAX_PATH * 2] = {};
        DWORD got = GetEnvironmentVariableW(L"LOCALAPPDATA", base, static_cast<DWORD>(std::size(base)));
        std::wstring local = got ? std::wstring(base, got) : (g_exe_dir + L"\\runtime");
        uint64_t hash64 = 0;
        std::memcpy(&hash64, pak + 8, 8);
        wchar_t tag[32] = {};
        std::swprintf(tag, std::size(tag), L"p%016llx", static_cast<unsigned long long>(hash64));
        std::wstring runtime_parent = local + L"\\HyperOrbit\\runtime";
        g_runtime = runtime_parent + L"\\" + tag;
        std::wstring mtx_name = std::wstring(L"Local\\HyperOrbit_AssetPak_") + tag;
        HANDLE mtx = CreateMutexW(nullptr, FALSE, mtx_name.c_str());
        if (mtx) WaitForSingleObject(mtx, 30000);
        extract(pak, n, g_runtime);
        cleanup_old_runtimes(runtime_parent, tag);
        if (mtx) {
            ReleaseMutex(mtx);
            CloseHandle(mtx);
        }
    }

    // 资源搜索根：① exe 上一级（仓库根，exe 在 build\ 时命中）② exe 同级 ③ 解包出的运行期目录。
    // 6.674：删掉原先那条写死「开发机盘符 + 仓库名」的绝对路径根——它等价于 ①，换机器/换盘符必失效。
    g_roots.push_back(g_exe_dir + L"\\..");
    g_roots.push_back(g_exe_dir);
    if (!g_runtime.empty()) g_roots.push_back(g_runtime);
}

const std::vector<std::wstring>& roots() { return g_roots; }

std::wstring find_rel(const wchar_t* rel) {
    for (const std::wstring& r : g_roots) {
        std::wstring p = r + L"\\assets\\" + rel;
        if (file_exists(p)) return p;
    }
    return std::wstring();
}

std::wstring sprite_root() {
    for (const std::wstring& r : g_roots) {
        std::wstring p = r + L"\\assets\\sprites";
        if (dir_exists(p)) return p;
    }
    return std::wstring();
}

std::wstring find_tool(const wchar_t* exe_name) {
    if (!g_runtime.empty()) {
        std::wstring p = g_runtime + L"\\tools\\" + exe_name;
        if (file_exists(p)) return p;
    }
    std::wstring beside = g_exe_dir + L"\\" + exe_name;
    if (file_exists(beside)) return beside;
    return std::wstring(exe_name);
}

const std::wstring& runtime_dir() { return g_runtime; }

}  // namespace assets

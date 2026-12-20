#include "assets.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace assets {
namespace {

std::wstring g_exe_dir;
std::wstring g_runtime;
std::vector<std::wstring> g_roots;
bool g_inited = false;

uint32_t crc32_of(const uint8_t* p, size_t n) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; ++i) {
        crc ^= p[i];
        for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xEDB88320u & (~(crc & 1u) + 1u));
    }
    return ~crc;
}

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

bool write_file(const std::wstring& path, const uint8_t* data, size_t size) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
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
    return ok;
}

const uint8_t* pak_data(size_t* out_size) {
    HRSRC r = FindResourceW(nullptr, L"ASSETPAK", MAKEINTRESOURCEW(10) /* RT_RCDATA */);
    if (!r) return nullptr;
    HGLOBAL g = LoadResource(nullptr, r);
    if (!g) return nullptr;
    void* p = LockResource(g);
    DWORD n = SizeofResource(nullptr, r);
    if (!p || n < 12) return nullptr;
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
    if (std::memcmp(d, "HORBPAK1", 8) != 0) return;
    uint32_t count = 0;
    std::memcpy(&count, d + 8, 4);
    size_t pos = 12;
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
        write_file(target, d + r.off, r.size);
    }
}

}  // namespace

void init() {
    if (g_inited) return;
    g_inited = true;
    g_exe_dir = exe_dir_of_self();

    size_t n = 0;
    if (const uint8_t* pak = pak_data(&n)) {
        wchar_t base[MAX_PATH * 2] = {};
        DWORD got = GetEnvironmentVariableW(L"LOCALAPPDATA", base, static_cast<DWORD>(std::size(base)));
        std::wstring local = got ? std::wstring(base, got) : (g_exe_dir + L"\\runtime");
        wchar_t tag[32] = {};
        std::swprintf(tag, std::size(tag), L"p%08x", crc32_of(pak, n));
        g_runtime = local + L"\\HyperOrbit\\runtime\\" + tag;
        extract(pak, n, g_runtime);
    }

    g_roots.push_back(g_exe_dir + L"\\..");
    g_roots.push_back(g_exe_dir);
    if (!g_runtime.empty()) g_roots.push_back(g_runtime);
    g_roots.push_back(L"D:\\HyperOrbit");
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

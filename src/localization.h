#pragma once
// ---------------------------------------------------------------------------
// RDString 本地化表（原版 ADOFAI 的 RDString / Localization）
//
// 真值来源：游戏 resources.assets 里名为 Translations 的 TextAsset（373123 B，
//   首行是 `2026/11/03, (04:41)` 注释，之后是标准 JSON）：
//     { "key": ["en","ko","zh-Hans","zh-Hant","es","pt","ja", ...], ... }
//   落地副本：assets\lang\Translations.json（tools 里由 temp\translations_dump.py 生成）。
//
// 语义对照 ADOFAI\LevelEvent.cs:140+ GetStringLocalized：
//   - 只替换**第一个** `[[key]]`，且 `]]` 必须在 `[[` 之后；
//   - 只有 key 命中 RDString 表才替换（RDString.GetWithCheck 的 exists），否则整串原样返回；
//   - 替换结果保留 `[[` 之前与 `]]` 之后的原文（即只把 `[[key]]` 这一段换成译文）。
// 语言列：原版跟 Persistence.language 走；本引擎用环境变量 HYPERORBIT_LANG 指定列号
//   （0=en 1=ko 2=zh-Hans 3=zh-Hant 4=es 5=pt 6=ja ...），缺省 0。
//   未找到表文件时一律返回原文（等价于原版 key 不存在）。
// ---------------------------------------------------------------------------
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#endif

#include "assets.h"

namespace ho {

struct RdTable {
    bool attempted = false;
    std::unordered_map<std::string, std::vector<std::string>> rows;

    static void append_utf8(std::string& out, uint32_t cp) {
        if (cp < 0x80) {
            out.push_back(static_cast<char>(cp));
        } else if (cp < 0x800) {
            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp < 0x10000) {
            out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }

    // 读一个 JSON 字符串（s[i] 必须指向开引号），返回解码后的内容并把 i 移到闭引号之后
    static bool read_json_string(const std::string& s, size_t& i, std::string& out) {
        if (i >= s.size() || s[i] != '"') return false;
        ++i;
        out.clear();
        while (i < s.size()) {
            const char c = s[i++];
            if (c == '"') return true;
            if (c != '\\') {
                out.push_back(c);
                continue;
            }
            if (i >= s.size()) return false;
            const char e = s[i++];
            switch (e) {
            case '"': out.push_back('"'); break;
            case '\\': out.push_back('\\'); break;
            case '/': out.push_back('/'); break;
            case 'b': out.push_back('\b'); break;
            case 'f': out.push_back('\f'); break;
            case 'n': out.push_back('\n'); break;
            case 'r': out.push_back('\r'); break;
            case 't': out.push_back('\t'); break;
            case 'u': {
                if (i + 4 > s.size()) return false;
                uint32_t cp = 0;
                for (int k = 0; k < 4; ++k) {
                    const char h = s[i + static_cast<size_t>(k)];
                    cp <<= 4;
                    if (h >= '0' && h <= '9') cp |= static_cast<uint32_t>(h - '0');
                    else if (h >= 'a' && h <= 'f') cp |= static_cast<uint32_t>(h - 'a' + 10);
                    else if (h >= 'A' && h <= 'F') cp |= static_cast<uint32_t>(h - 'A' + 10);
                    else return false;
                }
                i += 4;
                // UTF-16 代理对
                if (cp >= 0xD800 && cp <= 0xDBFF && i + 6 <= s.size() && s[i] == '\\' && s[i + 1] == 'u') {
                    uint32_t lo = 0;
                    bool ok = true;
                    for (int k = 0; k < 4; ++k) {
                        const char h = s[i + 2 + static_cast<size_t>(k)];
                        lo <<= 4;
                        if (h >= '0' && h <= '9') lo |= static_cast<uint32_t>(h - '0');
                        else if (h >= 'a' && h <= 'f') lo |= static_cast<uint32_t>(h - 'a' + 10);
                        else if (h >= 'A' && h <= 'F') lo |= static_cast<uint32_t>(h - 'A' + 10);
                        else ok = false;
                    }
                    if (ok && lo >= 0xDC00 && lo <= 0xDFFF) {
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                        i += 6;
                    }
                }
                append_utf8(out, cp);
                break;
            }
            default: out.push_back(e); break;
            }
        }
        return false;
    }

    void load() {
        if (attempted) return;
        attempted = true;
        std::ifstream f;
        {
            std::wstring wp = assets::find_rel(L"lang\\Translations.json");
            if (!wp.empty()) f.open(std::filesystem::path(wp), std::ios::binary);
        }
        if (!f) {
            std::fprintf(stderr, "[RDString] Translations.json 未找到，[[key]] 保持原文\n");
            return;
        }
        std::ostringstream ss;
        ss << f.rdbuf();
        const std::string s = ss.str();
        size_t i = s.find('{');
        if (i == std::string::npos) return;
        ++i;
        size_t n_ok = 0;
        while (i < s.size()) {
            while (i < s.size() && (s[i] == ' ' || s[i] == '\n' || s[i] == '\r' || s[i] == '\t' || s[i] == ',')) ++i;
            if (i >= s.size() || s[i] == '}') break;
            std::string key;
            if (!read_json_string(s, i, key)) break;
            while (i < s.size() && (s[i] == ' ' || s[i] == ':' || s[i] == '\n' || s[i] == '\r' || s[i] == '\t')) ++i;
            if (i >= s.size() || s[i] != '[') break;
            ++i;
            std::vector<std::string> cols;
            while (true) {
                while (i < s.size() && (s[i] == ' ' || s[i] == '\n' || s[i] == '\r' || s[i] == '\t' || s[i] == ',')) ++i;
                if (i >= s.size()) break;
                if (s[i] == ']') { ++i; break; }
                std::string v;
                if (!read_json_string(s, i, v)) break;
                cols.push_back(std::move(v));
            }
            rows.emplace(std::move(key), std::move(cols));
            ++n_ok;
        }
        std::fprintf(stderr, "[RDString] 载入 %zu 条本地化条目\n", n_ok);
    }

    static int effective_lang_index() {
        int lang = default_lang_index();
        if (const char* e = std::getenv("HYPERORBIT_LANG")) lang = std::atoi(e);
        return lang;
    }

    const std::string* find(const std::string& key) {
        load();
        const auto it = rows.find(key);
        if (it == rows.end() || it->second.empty()) return nullptr;
        int lang = effective_lang_index();
        if (lang < 0 || static_cast<size_t>(lang) >= it->second.size()) lang = 0;
        return &it->second[static_cast<size_t>(lang)];
    }

    // 原版跟 Persistence.language（游戏内语言设置）。本机实测该存档是简体中文
    //   （探针取证：obj_st 谱的 [[1-1.title]] 在原版显示为「宁在直中取」）。
    //   本引擎无法读到游戏设置，改成随系统 UI 语言：中文 → 2（zh-Hans），其余 → 0（en）；
    //   HYPERORBIT_LANG 可强制指定列号。
    static int default_lang_index() {
#ifdef _WIN32
        static const int k = [] {
            const LANGID lid = GetUserDefaultUILanguage();
            const WORD primary = PRIMARYLANGID(lid);
            if (primary == LANG_CHINESE) {
                const WORD sub = SUBLANGID(lid);
                // 繁体（台湾/香港/澳门）→ 3
                return (sub == SUBLANG_CHINESE_TRADITIONAL || sub == SUBLANG_CHINESE_HONGKONG ||
                        sub == SUBLANG_CHINESE_MACAU)
                           ? 3
                           : 2;
            }
            if (primary == LANG_KOREAN) return 1;
            if (primary == LANG_JAPANESE) return 6;
            if (primary == LANG_SPANISH) return 4;
            if (primary == LANG_PORTUGUESE) return 5;
            return 0;
        }();
        return k;
#else
        return 0;
#endif
    }
};

inline RdTable& rd_table() {
    static RdTable t;
    return t;
}

// scrTextDecoration.SetFont（scrTextDecoration.cs:64-77）+ RDString.GetFontDataForLanguage：
//   Default 字体走当前语言字体（简繁中文 lineSpacing=1.0、日文 1.1、韩文 0.75、其余 0.75）；
//   Arial/Comic/Courier/Georgia/Impact/Times 走 enFontData（0.75）。
//   Unity Text.lineSpacing 的基准值是 1，所以这直接是 Multi-line 行高的乘数。
inline float text_line_spacing_mul(uint8_t font_id) {
    if (font_id != 0) return 0.75f;
    const int lang = RdTable::effective_lang_index();
    if (lang == 2 || lang == 3) return 1.0f;
    if (lang == 6) return 1.1f;
    return 0.75f;   // en(0)/ko(1)/es(4)/pt(5)/其他
}

// ADOFAI\LevelEvent.cs:140+ GetStringLocalized（localizable=false 时原样返回）
inline std::string get_string_localized(const std::string& text, bool localizable = true) {
    if (!localizable) return text;
    const size_t a = text.find("[[");
    if (a == std::string::npos) return text;
    const size_t b = text.find("]]");
    if (b == std::string::npos || b <= a) return text;
    const std::string key = text.substr(a + 2, b - a - 2);
    const std::string* hit = rd_table().find(key);
    if (!hit) return text;
    return text.substr(0, a) + *hit + text.substr(b + 2);
}

}  // namespace ho

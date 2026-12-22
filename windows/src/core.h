// منطق مستقل عن Windows، تغطيه الاختبارات في tests/test_core.cpp
#pragma once
#include <cctype>
#include <cstdlib>
#include <cwctype>
#include <string>
#include <vector>

inline bool ValidTime(const std::wstring& t) {
    if (t.empty()) return true;
    for (wchar_t c : t) if (!(iswdigit(c) || c == L':' || c == L'.')) return false;
    return true;
}

// أول بصمة SHA-256 في السطر الذي ينتهي بـ name (أو في أي سطر إن كان name فارغًا)
inline std::string FindHash(const std::string& line, const std::string& name) {
    std::vector<std::string> words(1);
    for (char c : line) {
        if (isspace((unsigned char)c)) { if (!words.back().empty()) words.emplace_back(); }
        else words.back() += (char)tolower((unsigned char)c);
    }
    if (words.back().empty()) words.pop_back();
    if (words.empty() || (!name.empty() && words.back() != name && words.back() != "*" + name)) return "";
    for (const auto& w : words)
        if (w.size() == 64 && w.find_first_not_of("0123456789abcdef") == std::string::npos) return w;
    return "";
}

inline std::wstring Field(std::wstring v) {
    for (auto& c : v) if (c == L'\t' || c == L'\r' || c == L'\n') c = L' ';
    return v;
}

// خيارات الصيغة والجودة. mode: صفر فيديو، 1 صوت
inline std::wstring FormatArgs(int mode, int q, int codec, bool subs) {
    std::wstring cmd;
    if (mode == 0) {
        switch (q) {
            case 1: cmd += L" -f \"bv*[height<=1080]+ba/b[height<=1080]/bv*+ba/b\""; break;
            case 2: cmd += L" -f \"bv*[height<=720]+ba/b[height<=720]/bv*+ba/b\""; break;
            case 3: cmd += L" -f \"bv*[height<=480]+ba/b[height<=480]/bv*+ba/b\""; break;
            default: cmd += L" -f \"bv*+ba/b\""; break;
        }
        if (codec == 1) cmd += L" -S \"vcodec:h264,res,acodec:m4a\"";
        cmd += L" --merge-output-format mp4";
        if (subs) cmd += L" --write-subs --write-auto-subs --sub-langs \"ar.*,en.*\" --embed-subs";
    } else {
        const wchar_t* fmts[] = {L"mp3", L"m4a", L"flac"};
        cmd += L" -f \"ba/b\" -x --audio-format " + std::wstring(fmts[q < 3 ? q : 0]) + L" --audio-quality 0";
        if (subs) cmd += L" --write-subs --sub-langs \"ar.*,en.*\" --convert-subs lrc";
    }
    return cmd;
}

// سطر تقدم aria2c مثل: [#1a 5MiB/10MiB(50%) CN:4 DL:1MiB ETA:5s]
inline bool ParseAria(const std::string& s, int& pct, std::string& info) {
    if (s.size() <= 3 || s[0] != '[' || s[1] != '#') return false;
    size_t pp = s.find("%)");
    size_t lp = (pp == std::string::npos) ? std::string::npos : s.rfind('(', pp);
    if (pp == std::string::npos || lp == std::string::npos) return false;
    pct = atoi(s.c_str() + lp + 1);
    info = std::to_string(pct) + "%";
    for (const char* key : {"DL:", "ETA:"}) {
        size_t d = s.find(key);
        if (d != std::string::npos) info += "  " + s.substr(d, s.find_first_of(" ]", d) - d);
    }
    return true;
}

// هل الإصدار a (مثل "v2.10") أحدث من b؟ المقارنة رقمية جزءًا جزءًا
inline bool NewerVersion(const std::string& a, const std::string& b) {
    const char *x = a.c_str(), *y = b.c_str();
    if (*x == 'v') x++;
    if (*y == 'v') y++;
    while (*x || *y) {
        char *ex, *ey;
        long n = strtol(x, &ex, 10), m = strtol(y, &ey, 10);
        if (n != m) return n > m;
        x = *ex == '.' ? ex + 1 : "";
        y = *ey == '.' ? ey + 1 : "";
    }
    return false;
}

// قيمة tag_name من رد GitHub API
inline std::string ReleaseTag(const std::string& json) {
    size_t k = json.find("\"tag_name\"");
    if (k == std::string::npos) return "";
    size_t a = json.find('"', json.find(':', k));
    if (a == std::string::npos) return "";
    size_t b = json.find('"', a + 1);
    return b == std::string::npos ? "" : json.substr(a + 1, b - a - 1);
}

#include "common.h"
#include <filesystem>
#include <cstdarg>
#include <cmath>

namespace util {

std::wstring utf8ToWide(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    if (n <= 0) return L"";
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n);
    return w;
}

std::string wideToUtf8(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return "";
    std::string s(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}

bool readFile(const std::wstring& path, std::wstring& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::string bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    // 去掉 UTF-8 BOM
    if (bytes.size() >= 3 && (unsigned char)bytes[0] == 0xEF &&
        (unsigned char)bytes[1] == 0xBB && (unsigned char)bytes[2] == 0xBF)
        bytes = bytes.substr(3);
    out = utf8ToWide(bytes);
    return true;
}

bool writeFile(const std::wstring& path, const std::wstring& content) {
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    std::string bytes = wideToUtf8(content);
    f.write("\xEF\xBB\xBF", 3);
    f.write(bytes.data(), (std::streamsize)bytes.size());
    return f.good();
}

std::vector<std::wstring> split(const std::wstring& s, wchar_t delim) {
    std::vector<std::wstring> v;
    size_t start = 0;
    while (true) {
        size_t p = s.find(delim, start);
        if (p == std::wstring::npos) { v.push_back(s.substr(start)); break; }
        v.push_back(s.substr(start, p - start));
        start = p + 1;
    }
    return v;
}

std::wstring join(const std::vector<std::wstring>& v, const std::wstring& sep) {
    std::wstring s;
    for (size_t i = 0; i < v.size(); ++i) { if (i) s += sep; s += v[i]; }
    return s;
}

std::wstring trim(const std::wstring& s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == L' ' || s[a] == L'\t' || s[a] == L'\r' || s[a] == L'\n')) ++a;
    while (b > a && (s[b - 1] == L' ' || s[b - 1] == L'\t' || s[b - 1] == L'\r' || s[b - 1] == L'\n')) --b;
    return s.substr(a, b - a);
}

std::wstring lower(const std::wstring& s) {
    std::wstring r = s;
    for (auto& c : r) c = (wchar_t)towlower(c);
    return r;
}

std::wstring cleanField(const std::wstring& s) {
    std::wstring r;
    for (wchar_t c : trim(s)) {
        if (c == L'|' || c == L'\r' || c == L'\n') r += L' ';
        else r += c;
    }
    return trim(r);
}

std::wstring nowStr() {
    SYSTEMTIME t; GetLocalTime(&t);
    return fmt(L"%04d-%02d-%02d %02d:%02d:%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
}

std::wstring stamp() {
    SYSTEMTIME t; GetLocalTime(&t);
    return fmt(L"%04d%02d%02d_%02d%02d%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
}

bool dirExists(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

bool fileExists(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

bool createDirs(const std::wstring& p) {
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(p), ec);
    return !ec && dirExists(p);
}

std::wstring sanitize(const std::wstring& s) {
    std::wstring r;
    for (wchar_t c : s) {
        if (c == L'\\' || c == L'/' || c == L':' || c == L'*' || c == L'?' ||
            c == L'"' || c == L'<' || c == L'>' || c == L'|')
            r += L'_';
        else r += c;
    }
    return r;
}

std::vector<std::wstring> listDir(const std::wstring& dir) {
    std::vector<std::wstring> v;
    if (!dirExists(dir)) return v;
    std::error_code ec;
    for (auto& e : std::filesystem::directory_iterator(std::filesystem::path(dir), ec)) {
        if (ec) break;
        v.push_back(e.path().wstring());
    }
    std::sort(v.begin(), v.end());
    return v;
}

bool copyFile(const std::wstring& src, const std::wstring& dst) {
    return CopyFileW(src.c_str(), dst.c_str(), FALSE) != 0;
}

std::wstring fmt(const wchar_t* f, ...) {
    va_list ap; va_start(ap, f);
    wchar_t buf[4096];
    _vsnwprintf_s(buf, _TRUNCATE, f, ap);
    va_end(ap);
    return buf;
}

double round1(double v) { return std::round(v * 10.0) / 10.0; }

int toInt(const std::wstring& s, int def) {
    std::wstring t = trim(s);
    if (t.empty()) return def;
    try { size_t pos = 0; long v = std::stol(t, &pos); if (pos != t.size()) return def; return (int)v; }
    catch (...) { return def; }
}

double toDouble(const std::wstring& s, double def) {
    std::wstring t = trim(s);
    if (t.empty()) return def;
    try { size_t pos = 0; double v = std::stod(t, &pos); if (pos != t.size()) return def; return v; }
    catch (...) { return def; }
}

bool contains(const std::wstring& hay, const std::wstring& needle) {
    return lower(hay).find(lower(needle)) != std::wstring::npos;
}

std::wstring exeDir() {
    wchar_t buf[MAX_PATH];
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::wstring exe(buf);
    size_t p = exe.find_last_of(L"\\/");
    return p == std::wstring::npos ? L".\\" : exe.substr(0, p + 1);
}

static int cjkWidth(const std::wstring& s) {
    int w = 0;
    for (wchar_t c : s) {
        if ((c >= 0x2E80 && c <= 0x9FFF) || (c >= 0xF900 && c <= 0xFAFF) || (c >= 0xFF00 && c <= 0xFFEF))
            w += 2;
        else w += 1;
    }
    return w;
}

std::wstring padCjk(const std::wstring& s, int width) {
    int w = cjkWidth(s);
    if (w >= width) return s + L" ";
    return s + std::wstring(width - w, L' ');
}

}

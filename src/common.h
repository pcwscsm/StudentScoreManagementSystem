#pragma once
// ============================================================
// 学生成绩管理系统 - 公共头文件
// Win32 图形界面版（C++17 / MSVC / 原生 Win32 API + GDI）
// ============================================================
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <memory>
#include <functional>
#include <utility>
#include <cwctype>

// 使用 Common Controls v6（启用视觉样式）
#pragma comment(linker,"\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

namespace util {

std::wstring utf8ToWide(const std::string& s);
std::string  wideToUtf8(const std::wstring& s);
bool readFile(const std::wstring& path, std::wstring& out);          // UTF-8 -> wstring
bool writeFile(const std::wstring& path, const std::wstring& content); // wstring -> UTF-8(带BOM)
std::vector<std::wstring> split(const std::wstring& s, wchar_t delim);
std::wstring join(const std::vector<std::wstring>& v, const std::wstring& sep);
std::wstring trim(const std::wstring& s);
std::wstring lower(const std::wstring& s);
std::wstring cleanField(const std::wstring& s);   // 去掉 | 与换行，保护文件格式
std::wstring nowStr();                            // yyyy-MM-dd HH:mm:ss
std::wstring stamp();                              // yyyyMMdd_HHmmss
bool dirExists(const std::wstring& p);
bool fileExists(const std::wstring& p);
bool createDirs(const std::wstring& p);
std::wstring sanitize(const std::wstring& s);      // 文件名安全化
std::vector<std::wstring> listDir(const std::wstring& dir);
bool copyFile(const std::wstring& src, const std::wstring& dst);
std::wstring fmt(const wchar_t* f, ...);
double round1(double v);
int toInt(const std::wstring& s, int def);
double toDouble(const std::wstring& s, double def);
bool contains(const std::wstring& hay, const std::wstring& needle); // 不区分大小写
std::wstring exeDir();                             // 可执行程序所在目录
std::wstring padCjk(const std::wstring& s, int width); // 按中日韩全角宽度补空格

}

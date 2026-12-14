#pragma once
#include "common.h"

// ============================================================
// UI 公共框架：窗口基类、模态表单、控件辅助函数
// ============================================================

void uiInit(HINSTANCE hInst);
HFONT uiFont();

// 控件创建辅助（坐标均相对于父窗口客户区）
HWND mkLabel(HWND parent, const std::wstring& text, int x, int y, int w, int h);
HWND mkEdit(HWND parent, const std::wstring& text, int x, int y, int w, int h, int id,
            bool readonly = false, bool password = false);
HWND mkButton(HWND parent, const std::wstring& text, int x, int y, int w, int h, int id);
HWND mkCombo(HWND parent, int x, int y, int w, int h, int id, const std::vector<std::wstring>& items);
HWND mkList(HWND parent, int x, int y, int w, int h, int id, bool multi = false);
HWND mkGroup(HWND parent, const std::wstring& text, int x, int y, int w, int h);

// ListView 辅助
void setListColumns(HWND lv, const std::vector<std::pair<std::wstring, int>>& cols);
void listResetColumns(HWND lv);
void listAddRow(HWND lv, const std::vector<std::wstring>& cells);
void listClear(HWND lv);
int listSelected(HWND lv);
std::vector<int> listSelectedRows(HWND lv);
std::wstring listCell(HWND lv, int row, int col);

// 控件取值辅助
std::wstring editText(HWND ed);
void setEditText(HWND ed, const std::wstring& s);
int comboSelected(HWND cb);
void setComboSelected(HWND cb, int idx);
std::wstring comboText(HWND cb);

// 弹窗提示（需求：关键操作配有弹窗提示）
void msgInfo(HWND parent, const std::wstring& s);
void msgErr(HWND parent, const std::wstring& s);
bool confirm(HWND parent, const std::wstring& s);

// 文件选择
bool openFileDialog(HWND parent, std::wstring& out);

void centerWindow(HWND hwnd);

// 布局管理：窗口最大化/缩放时，子控件按初始比例自适应重排
void layoutInit(HWND parent);              // 窗口控件建完后调用，记录设计尺寸与控件快照
void layoutApply(HWND parent, int w, int h); // WM_SIZE 时调用
void layoutCleanup(HWND parent);           // 窗口销毁时清理

// 顶级窗口基类（角色主窗口、登录窗口）
class Window {
public:
    HWND hwnd = nullptr;
    virtual ~Window() {}
    virtual LRESULT handle(UINT msg, WPARAM wp, LPARAM lp) { return DefWindowProcW(hwnd, msg, wp, lp); }
    void create(const std::wstring& title, int w, int h);
    void close();
    static LRESULT CALLBACK sProc(HWND h, UINT m, WPARAM w, LPARAM l);
};

// 模态表单基类（弹出对话框）
class ModalForm {
public:
    HWND hwnd = nullptr;
    HWND parent = nullptr;
    int result = 0;
    std::wstring title;
    int width = 0, height = 0;
    virtual ~ModalForm() {}
    virtual LRESULT onCreate(WPARAM, LPARAM) { return 0; }
    virtual LRESULT onCommand(WPARAM wp, LPARAM lp) { return 0; }
    virtual LRESULT onNotify(WPARAM, LPARAM) { return 0; }
    virtual LRESULT onOther(UINT, WPARAM, LPARAM) { return DefWindowProcW(hwnd, 0, 0, 0); }
    int show(HWND parent, const std::wstring& title, int w, int h);
    void close(int r = 0);
    static LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
};

void registerChartCanvas();   // charts.cpp 中实现，uiInit 时调用

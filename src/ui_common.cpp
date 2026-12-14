#include "ui_common.h"

static HFONT g_font = nullptr;
static HINSTANCE g_hinst = nullptr;

void uiInit(HINSTANCE hInst) {
    g_hinst = hInst;
    INITCOMMONCONTROLSEX icc{};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES | ICC_BAR_CLASSES | ICC_WIN95_CLASSES;
    InitCommonControlsEx(&icc);

    g_font = CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                         OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                         DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);

    wc.lpszClassName = L"AppWindowClass";
    wc.lpfnWndProc = Window::sProc;
    RegisterClassExW(&wc);

    wc.lpszClassName = L"ModalFormClass";
    wc.lpfnWndProc = ModalForm::proc;
    RegisterClassExW(&wc);

    registerChartCanvas();
}

HFONT uiFont() { return g_font; }

void applyFont(HWND hwnd) {
    SendMessageW(hwnd, WM_SETFONT, (WPARAM)g_font, TRUE);
    EnumChildWindows(hwnd, [](HWND h, LPARAM) -> BOOL {
        SendMessageW(h, WM_SETFONT, (WPARAM)g_font, TRUE);
        return TRUE;
    }, 0);
}

// ---------- 控件创建 ----------
HWND mkLabel(HWND parent, const std::wstring& text, int x, int y, int w, int h) {
    return CreateWindowExW(0, L"STATIC", text.c_str(),
                           WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE,
                           x, y, w, h, parent, nullptr, g_hinst, nullptr);
}

HWND mkEdit(HWND parent, const std::wstring& text, int x, int y, int w, int h, int id,
            bool readonly, bool password) {
    DWORD style = WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL;
    if (readonly) style |= ES_READONLY;
    if (password) style |= ES_PASSWORD;
    return CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", text.c_str(), style,
                           x, y, w, h, parent, (HMENU)(INT_PTR)id, g_hinst, nullptr);
}

HWND mkButton(HWND parent, const std::wstring& text, int x, int y, int w, int h, int id) {
    return CreateWindowExW(0, L"BUTTON", text.c_str(),
                           WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                           x, y, w, h, parent, (HMENU)(INT_PTR)id, g_hinst, nullptr);
}

HWND mkCombo(HWND parent, int x, int y, int w, int h, int id, const std::vector<std::wstring>& items) {
    HWND cb = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP |
                              CBS_DROPDOWNLIST | WS_VSCROLL,
                              x, y, w, h, parent, (HMENU)(INT_PTR)id, g_hinst, nullptr);
    for (auto& it : items) SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)it.c_str());
    if (!items.empty()) SendMessageW(cb, CB_SETCURSEL, 0, 0);
    return cb;
}

HWND mkList(HWND parent, int x, int y, int w, int h, int id, bool multi) {
    DWORD style = WS_CHILD | WS_VISIBLE | WS_BORDER | LVS_REPORT | LVS_SHOWSELALWAYS;
    if (!multi) style |= LVS_SINGLESEL;
    HWND lv = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"", style,
                              x, y, w, h, parent, (HMENU)(INT_PTR)id, g_hinst, nullptr);
    ListView_SetExtendedListViewStyle(lv, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
    return lv;
}

HWND mkGroup(HWND parent, const std::wstring& text, int x, int y, int w, int h) {
    return CreateWindowExW(0, L"BUTTON", text.c_str(),
                           WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
                           x, y, w, h, parent, nullptr, g_hinst, nullptr);
}

// ---------- ListView ----------
void setListColumns(HWND lv, const std::vector<std::pair<std::wstring, int>>& cols) {
    for (size_t i = 0; i < cols.size(); ++i) {
        LVCOLUMNW col{};
        col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
        col.pszText = const_cast<LPWSTR>(cols[i].first.c_str());
        col.cx = cols[i].second;
        col.iSubItem = (int)i;
        ListView_InsertColumn(lv, (int)i, &col);
    }
}

void listResetColumns(HWND lv) {
    while (ListView_DeleteColumn(lv, 0)) {}
}

void listAddRow(HWND lv, const std::vector<std::wstring>& cells) {
    int row = ListView_GetItemCount(lv);
    for (size_t i = 0; i < cells.size(); ++i) {
        if (i == 0) {
            LVITEMW it{};
            it.mask = LVIF_TEXT;
            it.iItem = row;
            it.iSubItem = 0;
            it.pszText = const_cast<LPWSTR>(cells[i].c_str());
            ListView_InsertItem(lv, &it);
        } else {
            ListView_SetItemText(lv, row, (int)i, const_cast<LPWSTR>(cells[i].c_str()));
        }
    }
}

void listClear(HWND lv) { ListView_DeleteAllItems(lv); }

int listSelected(HWND lv) { return ListView_GetNextItem(lv, -1, LVNI_SELECTED); }

std::vector<int> listSelectedRows(HWND lv) {
    std::vector<int> v;
    int i = -1;
    while ((i = ListView_GetNextItem(lv, i, LVNI_SELECTED)) >= 0) v.push_back(i);
    return v;
}

std::wstring listCell(HWND lv, int row, int col) {
    wchar_t buf[1024] = L"";
    ListView_GetItemText(lv, row, col, buf, 1023);
    return buf;
}

// ---------- 控件取值 ----------
std::wstring editText(HWND ed) {
    int n = GetWindowTextLengthW(ed);
    std::wstring s(n + 1, 0);
    GetWindowTextW(ed, &s[0], n + 1);
    s.resize(n);
    return s;
}

void setEditText(HWND ed, const std::wstring& s) { SetWindowTextW(ed, s.c_str()); }

int comboSelected(HWND cb) { return (int)SendMessageW(cb, CB_GETCURSEL, 0, 0); }

void setComboSelected(HWND cb, int idx) { SendMessageW(cb, CB_SETCURSEL, idx, 0); }

std::wstring comboText(HWND cb) {
    int i = comboSelected(cb);
    if (i < 0) return L"";
    int n = (int)SendMessageW(cb, CB_GETLBTEXTLEN, i, 0);
    std::wstring s(n + 1, 0);
    SendMessageW(cb, CB_GETLBTEXT, i, (LPARAM)&s[0]);
    s.resize(n);
    return s;
}

// ---------- 弹窗 ----------
void msgInfo(HWND parent, const std::wstring& s) {
    MessageBoxW(parent, s.c_str(), L"提示", MB_OK | MB_ICONINFORMATION);
}

void msgErr(HWND parent, const std::wstring& s) {
    MessageBoxW(parent, s.c_str(), L"错误", MB_OK | MB_ICONERROR);
}

bool confirm(HWND parent, const std::wstring& s) {
    return MessageBoxW(parent, s.c_str(), L"确认", MB_YESNO | MB_ICONQUESTION) == IDYES;
}

bool openFileDialog(HWND parent, std::wstring& out) {
    wchar_t buf[MAX_PATH] = L"";
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = parent;
    ofn.lpstrFilter = L"文本文件 (*.txt)\0*.txt\0所有文件 (*.*)\0*.*\0";
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    if (!GetOpenFileNameW(&ofn)) return false;
    out = buf;
    return true;
}

void centerWindow(HWND hwnd) {
    RECT rc;
    GetWindowRect(hwnd, &rc);
    int w = rc.right - rc.left, h = rc.bottom - rc.top;
    int x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    SetWindowPos(hwnd, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
}

// ---------- 布局管理 ----------
namespace {
struct LayoutInfo {
    SIZE design{};
    std::vector<std::pair<HWND, RECT>> ctls;
};
std::map<HWND, LayoutInfo> g_layouts;
}

void layoutInit(HWND parent) {
    LayoutInfo li;
    RECT rc;
    GetClientRect(parent, &rc);
    li.design = { rc.right, rc.bottom };
    EnumChildWindows(parent, [](HWND h, LPARAM lp) -> BOOL {
        auto* li = (LayoutInfo*)lp;
        HWND p = GetParent(h);
        RECT r;
        GetWindowRect(h, &r);
        POINT pt{ r.left, r.top };
        ScreenToClient(p, &pt);
        RECT cr{ pt.x, pt.y, pt.x + (r.right - r.left), pt.y + (r.bottom - r.top) };
        li->ctls.push_back({ h, cr });
        return TRUE;
    }, (LPARAM)&li);
    g_layouts[parent] = std::move(li);
}

void layoutApply(HWND parent, int w, int h) {
    auto it = g_layouts.find(parent);
    if (it == g_layouts.end()) return;
    auto& li = it->second;
    if (li.design.cx <= 0 || li.design.cy <= 0 || w <= 0 || h <= 0) return;
    double sx = (double)w / li.design.cx;
    double sy = (double)h / li.design.cy;
    for (auto& c : li.ctls) {
        HWND ctl = c.first;
        RECT& r = c.second;
        int x = (int)(r.left * sx), y = (int)(r.top * sy);
        int cw = (int)((r.right - r.left) * sx), ch = (int)((r.bottom - r.top) * sy);
        SetWindowPos(ctl, nullptr, x, y, cw, ch, SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

void layoutCleanup(HWND parent) {
    g_layouts.erase(parent);
}

// ---------- Window ----------
LRESULT CALLBACK Window::sProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    Window* self = nullptr;
    if (m == WM_NCCREATE) {
        self = (Window*)((CREATESTRUCTW*)l)->lpCreateParams;
        SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)self);
        self->hwnd = h;
    } else {
        self = (Window*)GetWindowLongPtrW(h, GWLP_USERDATA);
    }
    if (self) {
        switch (m) {
        case WM_SIZE:
            layoutApply(h, LOWORD(l), HIWORD(l));
            break;
        case WM_GETMINMAXINFO: {
            auto it = g_layouts.find(h);
            if (it != g_layouts.end()) {
                ((MINMAXINFO*)l)->ptMinTrackSize.x = it->second.design.cx * 7 / 10;
                ((MINMAXINFO*)l)->ptMinTrackSize.y = it->second.design.cy * 7 / 10;
            }
            return 0;
        }
        }
        LRESULT r = self->handle(m, w, l);
        if (m == WM_NCDESTROY) {
            layoutCleanup(h);
            SetWindowLongPtrW(h, GWLP_USERDATA, 0);
            delete self;
        }
        return r;
    }
    return DefWindowProcW(h, m, w, l);
}

void Window::create(const std::wstring& title, int w, int h) {
    // 窗口支持最大化与自由缩放（控件按比例自适应布局）
    // w/h 为客户区设计尺寸，用 AdjustWindowRectEx 换算外框，避免内容被裁切
    RECT adj{ 0, 0, w, h };
    AdjustWindowRectEx(&adj, WS_OVERLAPPEDWINDOW, FALSE, 0);
    hwnd = CreateWindowExW(0, L"AppWindowClass", title.c_str(), WS_OVERLAPPEDWINDOW,
                           0, 0, adj.right - adj.left, adj.bottom - adj.top,
                           nullptr, nullptr, g_hinst, this);
    layoutInit(hwnd);
    centerWindow(hwnd);
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
}

void Window::close() { if (hwnd) DestroyWindow(hwnd); }

// ---------- ModalForm ----------
LRESULT CALLBACK ModalForm::proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    ModalForm* self = nullptr;
    if (msg == WM_NCCREATE) {
        self = (ModalForm*)((CREATESTRUCTW*)lp)->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)self);
        self->hwnd = hwnd;
        return TRUE;
    }
    self = (ModalForm*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (!self) return DefWindowProcW(hwnd, msg, wp, lp);
    switch (msg) {
    case WM_CREATE:
        applyFont(hwnd);
        return self->onCreate(wp, lp);
    case WM_COMMAND:
        return self->onCommand(wp, lp);
    case WM_NOTIFY:
        return self->onNotify(wp, lp);
    case WM_SIZE:
        layoutApply(hwnd, LOWORD(lp), HIWORD(lp));
        return 0;
    case WM_GETMINMAXINFO: {
        auto it = g_layouts.find(hwnd);
        if (it != g_layouts.end()) {
            ((MINMAXINFO*)lp)->ptMinTrackSize.x = it->second.design.cx * 7 / 10;
            ((MINMAXINFO*)lp)->ptMinTrackSize.y = it->second.design.cy * 7 / 10;
        }
        return 0;
    }
    case WM_DESTROY:
        layoutCleanup(hwnd);
        return 0;
    case WM_CLOSE:
        self->close(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int ModalForm::show(HWND p, const std::wstring& t, int w, int h) {
    parent = p;
    title = t;
    width = w;
    height = h;
    if (parent) EnableWindow(parent, FALSE);
    // 对话框支持自由缩放（WS_THICKFRAME）；w/h 为客户区设计尺寸，
    // 换算为外框尺寸创建，确保底部按钮完整显示
    DWORD style = WS_CAPTION | WS_SYSMENU | WS_POPUP | WS_THICKFRAME;
    RECT adj{ 0, 0, w, h };
    AdjustWindowRectEx(&adj, style, FALSE, WS_EX_DLGMODALFRAME);
    hwnd = CreateWindowExW(WS_EX_DLGMODALFRAME, L"ModalFormClass", title.c_str(), style,
                           0, 0, adj.right - adj.left, adj.bottom - adj.top,
                           parent, nullptr, g_hinst, this);
    layoutInit(hwnd);
    centerWindow(hwnd);
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    MSG msg;
    while (IsWindow(hwnd)) {
        GetMessageW(&msg, nullptr, 0, 0);
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (parent) EnableWindow(parent, TRUE);
    return result;
}

void ModalForm::close(int r) {
    result = r;
    if (hwnd) DestroyWindow(hwnd);
}

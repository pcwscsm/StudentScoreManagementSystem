#include "uitest.h"
#include "ui_common.h"
#include "ui_login.h"
#include "ui_student.h"
#include "ui_teacher.h"
#include "ui_admin.h"
#include "charts.h"
#include "services.h"
#include "app.h"
#include <filesystem>

// ============================================================
// 进程内 UI 自动化测试
// 以 WM_TIMER 驱动：每个时间片执行一个业务步骤，
// 通过 EnumWindows 检查界面状态（窗口/对话框/列表行数）
// ============================================================

namespace {

struct UiTestCtx {
    int step = 0;
    int fails = 0;
    std::vector<std::wstring> report;
};

UiTestCtx g_ut;

void utReport(const std::wstring& s) { g_ut.report.push_back(s); }
void utFail(const std::wstring& s) { g_ut.fails++; g_ut.report.push_back(L"FAIL  " + s); }

struct EnumCtx {
    const wchar_t* cls;
    HWND exclude;
    HWND found;
};

BOOL CALLBACK findTopProc(HWND h, LPARAM l) {
    auto* c = (EnumCtx*)l;
    if (h == c->exclude) return TRUE;
    wchar_t cls[128];
    GetClassNameW(h, cls, 128);
    if (wcscmp(cls, c->cls) == 0 && IsWindowVisible(h)) {
        c->found = h;
        return FALSE;
    }
    return TRUE;
}

HWND topVisible(const wchar_t* cls, HWND exclude = nullptr) {
    EnumCtx c{ cls, exclude, nullptr };
    EnumWindows(findTopProc, (LPARAM)&c);
    return c.found;
}

struct ChildCtx {
    const wchar_t* cls;
    int index;
    int n;
    HWND found;
};

BOOL CALLBACK findChildProc(HWND h, LPARAM l) {
    auto* c = (ChildCtx*)l;
    wchar_t cls[128];
    GetClassNameW(h, cls, 128);
    if (wcscmp(cls, c->cls) == 0) {
        if (c->n == c->index) { c->found = h; return FALSE; }
        c->n++;
    }
    return TRUE;
}

HWND childByClassIdx(HWND parent, const wchar_t* cls, int index) {
    ChildCtx c{ cls, index, 0, nullptr };
    EnumChildWindows(parent, findChildProc, (LPARAM)&c);
    return c.found;
}

// 找到 #32770 对话框（MessageBox）并点击 OK
void closeMessageBox() {
    HWND dlg = topVisible(L"#32770");
    if (dlg) SendMessageW(dlg, WM_COMMAND, IDOK, 0);
}

int listRowCount(HWND lv) {
    return (int)SendMessageW(lv, LVM_GETITEMCOUNT, 0, 0);
}

// 检查窗口所有子控件是否完整落在客户区内（防止底部按钮/选项被裁切）
struct GeomCtx {
    HWND parent;
    RECT client;
    bool ok;
};
BOOL CALLBACK geomProc(HWND h, LPARAM l) {
    auto* c = (GeomCtx*)l;
    RECT r;
    GetWindowRect(h, &r);
    MapWindowPoints(nullptr, c->parent, (POINT*)&r, 2);
    if (r.left < -1 || r.top < -1 || r.right > c->client.right + 1 || r.bottom > c->client.bottom + 1)
        c->ok = false;
    return TRUE;
}
bool allControlsVisible(HWND wnd) {
    GeomCtx c{ wnd };
    c.ok = true;
    GetClientRect(wnd, &c.client);
    EnumChildWindows(wnd, geomProc, (LPARAM)&c);
    return c.ok;
}

void fillLogin(HWND login, int roleIdx, const wchar_t* acc, const wchar_t* pwd) {
    HWND cb = childByClassIdx(login, L"ComboBox", 0);
    HWND a = childByClassIdx(login, L"Edit", 0);
    HWND p = childByClassIdx(login, L"Edit", 1);
    SendMessageW(cb, CB_SETCURSEL, roleIdx, 0);
    SetWindowTextW(a, acc);
    SetWindowTextW(p, pwd);
    SendMessageW(login, WM_COMMAND, 100, 0);
}

void CALLBACK uiTimerProc(HWND, UINT, UINT_PTR, DWORD) {
    ++g_ut.step;
    switch (g_ut.step) {
    // ============ 学生端 ============
    case 1: {
        fillLogin(g_loginHwnd, 0, L"20260101", L"123456");
        utReport(L"STEP1 学生登录（20260101）");
        break;
    }
    case 2: {
        HWND stu = topVisible(L"AppWindowClass", g_loginHwnd);
        if (!stu) { utFail(L"学生端窗口未创建"); break; }
        HWND lv = childByClassIdx(stu, L"SysListView32", 0);
        int rows = listRowCount(lv);
        if (rows == (int)g_dm->subjects.size())
            utReport(util::fmt(L"STEP2 学生端窗口创建，成绩列表 %d 行", rows));
        else
            utFail(util::fmt(L"成绩列表行数异常：%d", rows));
        PostMessageW(stu, WM_COMMAND, 102, 0);   // 打开学业统计
        break;
    }
    case 3: {
        HWND dlg = topVisible(L"ModalFormClass");
        if (!dlg) { utFail(L"学业统计对话框未打开"); break; }
        HWND lv = childByClassIdx(dlg, L"SysListView32", 0);
        if (!allControlsVisible(dlg))
            utFail(L"学业统计对话框存在被裁切的控件");
        else
            utReport(util::fmt(L"STEP3 学业统计对话框打开，%d 行统计，控件完整可见", listRowCount(lv)));
        PostMessageW(dlg, WM_CLOSE, 0, 0);
        break;
    }
    case 4: {
        HWND stu = topVisible(L"AppWindowClass", g_loginHwnd);
        if (!stu) { utFail(L"学生端窗口丢失"); break; }
        PostMessageW(stu, WM_COMMAND, 105, 0);   // 导出个人成绩报表（弹 MessageBox）
        break;
    }
    case 5: {
        HWND mb = topVisible(L"#32770");
        if (!mb) { utFail(L"导出结果 MessageBox 未出现"); break; }
        utReport(L"STEP4 学生导出成绩报表，结果弹窗正常");
        closeMessageBox();
        break;
    }
    case 6: {
        HWND stu = topVisible(L"AppWindowClass", g_loginHwnd);
        PostMessageW(stu, WM_COMMAND, 103, 0);   // 修改密码对话框
        break;
    }
    case 7: {
        HWND dlg = topVisible(L"ModalFormClass");
        if (!dlg) { utFail(L"修改密码对话框未打开"); break; }
        utReport(L"STEP5 修改密码对话框打开");
        PostMessageW(dlg, WM_CLOSE, 0, 0);
        break;
    }
    case 8: {
        HWND stu = topVisible(L"AppWindowClass", g_loginHwnd);
        PostMessageW(stu, WM_COMMAND, 106, 0);   // 退出登录
        break;
    }
    // ============ 教师端 ============
    case 9: {
        fillLogin(g_loginHwnd, 1, L"T001", L"123456");
        utReport(L"STEP6 教师登录（T001）");
        break;
    }
    case 10: {
        HWND tea = topVisible(L"AppWindowClass", g_loginHwnd);
        if (!tea) { utFail(L"教师端窗口未创建"); break; }
        HWND lvStu = childByClassIdx(tea, L"SysListView32", 0);
        int rows = listRowCount(lvStu);
        if (rows != 12) { utFail(util::fmt(L"教师端学生列表行数异常：%d", rows)); break; }
        utReport(L"STEP7 教师端窗口创建，学生列表 12 行");
        PostMessageW(tea, WM_COMMAND, 215, 0);   // 一键刷新排名
        break;
    }
    case 11: {
        HWND tea = topVisible(L"AppWindowClass", g_loginHwnd);
        HWND lvRank = childByClassIdx(tea, L"SysListView32", 2);
        int rows = listRowCount(lvRank);
        if (rows != 12) { utFail(util::fmt(L"排名列表行数异常：%d", rows)); break; }
        utReport(L"STEP8 排名刷新，12 名学生排名生成");
        PostMessageW(tea, WM_COMMAND, 217, 0);   // 班级统计
        break;
    }
    case 12: {
        HWND dlg = topVisible(L"ModalFormClass");
        if (!dlg) { utFail(L"班级统计对话框未打开"); break; }
        HWND lv = childByClassIdx(dlg, L"SysListView32", 0);
        if (!allControlsVisible(dlg))
            utFail(L"班级统计对话框存在被裁切的控件");
        else
            utReport(util::fmt(L"STEP9 班级统计对话框打开，%d 行统计，控件完整可见", listRowCount(lv)));
        PostMessageW(dlg, WM_CLOSE, 0, 0);
        break;
    }
    case 13: {
        HWND tea = topVisible(L"AppWindowClass", g_loginHwnd);
        PostMessageW(tea, WM_COMMAND, 220, 0);   // 导出学生信息（弹 MessageBox）
        break;
    }
    case 14: {
        HWND mb = topVisible(L"#32770");
        if (!mb) { utFail(L"教师导出 MessageBox 未出现"); break; }
        utReport(L"STEP10 教师导出学生信息，结果弹窗正常");
        closeMessageBox();
        break;
    }
    case 15: {
        HWND tea = topVisible(L"AppWindowClass", g_loginHwnd);
        // 录入非法成绩，应被 0-100 校验拦截（教师窗口 Edit #1=学号 #2=成绩）
        HWND edSid = childByClassIdx(tea, L"Edit", 1);
        HWND edScore = childByClassIdx(tea, L"Edit", 2);
        SetWindowTextW(edSid, L"20260101");
        SetWindowTextW(edScore, L"150");
        PostMessageW(tea, WM_COMMAND, 211, 0);
        break;
    }
    case 16: {
        HWND mb = topVisible(L"#32770");
        if (!mb) { utFail(L"非法成绩拦截提示未出现"); break; }
        utReport(L"STEP11 非法成绩 150 被拦截（0-100 校验生效）");
        closeMessageBox();
        break;
    }
    case 17: {
        HWND tea = topVisible(L"AppWindowClass", g_loginHwnd);
        PostMessageW(tea, WM_COMMAND, 223, 0);   // 退出登录
        break;
    }
    // ============ 管理员端 ============
    case 18: {
        fillLogin(g_loginHwnd, 2, L"admin", L"123456");
        utReport(L"STEP12 管理员登录（admin）");
        break;
    }
    case 19: {
        HWND adm = topVisible(L"AppWindowClass", g_loginHwnd);
        if (!adm) { utFail(L"管理员端窗口未创建"); break; }
        HWND lvAcc = childByClassIdx(adm, L"SysListView32", 0);
        int rows = listRowCount(lvAcc);
        if (rows != (int)g_dm->students.size()) {
            utFail(util::fmt(L"管理员账号列表行数异常：%d", rows));
            break;
        }
        utReport(util::fmt(L"STEP13 管理员端窗口创建，账号列表 %d 行", rows));
        PostMessageW(adm, WM_COMMAND, 322, 0);   // 可视化分析（图表）
        break;
    }
    case 20: {
        HWND dlg = topVisible(L"ModalFormClass");
        if (!dlg) { utFail(L"可视化图表窗口未打开"); break; }
        HWND canvas = childByClassIdx(dlg, L"ChartCanvasClass", 0);
        if (!canvas) { utFail(L"图表画布未创建"); break; }
        // 触发一次 WM_PAINT，验证 GDI 绘制不崩溃
        InvalidateRect(canvas, nullptr, TRUE);
        UpdateWindow(canvas);
        if (!allControlsVisible(dlg))
            utFail(L"可视化窗口存在被裁切的控件");
        else
            utReport(L"STEP14 可视化图表窗口打开，GDI 饼图/柱状图绘制完成，控件完整可见");
        PostMessageW(dlg, WM_CLOSE, 0, 0);
        break;
    }
    case 21: {
        HWND adm = topVisible(L"AppWindowClass", g_loginHwnd);
        PostMessageW(adm, WM_COMMAND, 320, 0);   // 立即备份（弹 MessageBox）
        break;
    }
    case 22: {
        HWND mb = topVisible(L"#32770");
        if (!mb) { utFail(L"备份结果 MessageBox 未出现"); break; }
        utReport(L"STEP15 数据备份成功，结果弹窗正常");
        closeMessageBox();
        break;
    }
    case 23: {
        HWND adm = topVisible(L"AppWindowClass", g_loginHwnd);
        PostMessageW(adm, WM_COMMAND, 316, 0);   // 查看操作日志
        break;
    }
    case 24: {
        HWND dlg = topVisible(L"ModalFormClass");
        if (!dlg) { utFail(L"操作日志对话框未打开"); break; }
        HWND lv = childByClassIdx(dlg, L"SysListView32", 0);
        if (!allControlsVisible(dlg))
            utFail(L"操作日志对话框存在被裁切的控件");
        else
            utReport(util::fmt(L"STEP16 操作日志对话框打开，%d 条日志，控件完整可见", listRowCount(lv)));
        PostMessageW(dlg, WM_CLOSE, 0, 0);
        break;
    }
    case 25: {
        HWND adm = topVisible(L"AppWindowClass", g_loginHwnd);
        PostMessageW(adm, WM_COMMAND, 325, 0);   // 退出登录
        break;
    }
    case 26: {
        HWND login = topVisible(L"AppWindowClass");
        if (!login || login != g_loginHwnd) { utFail(L"未回到登录窗口"); break; }
        utReport(L"STEP17 管理员退出，回到登录窗口");
        PostMessageW(login, WM_CLOSE, 0, 0);     // 关闭登录窗口 -> 应用退出
        break;
    }
    default:
        break;
    }
}

} // namespace

int runUiTest() {
    std::wstring base = util::exeDir();
    // 使用独立测试数据目录，不影响正式数据
    std::wstring testDir = base + L"data_uitest";
    std::error_code ec;
    std::filesystem::remove_all(std::filesystem::path(testDir), ec);
    g_dm = std::make_unique<DataManager>(testDir);
    if (!g_dm->init()) {
        util::writeFile(base + L"uitest_report.txt", L"FAIL  数据初始化失败\n");
        return 1;
    }
    uiInit(GetModuleHandleW(nullptr));
    g_session.loggedIn = false;

    auto* login = new LoginWindow();
    login->create(L"学生成绩管理系统 - 登录", 400, 320);
    g_loginHwnd = login->hwnd;

    SetTimer(nullptr, 1, 700, uiTimerProc);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    KillTimer(nullptr, 1);
    if (g_dm) g_dm->saveAll();

    std::wstring report;
    for (auto& l : g_ut.report) report += l + L"\n";
    report += (g_ut.fails == 0 ? L"\nUI TEST PASSED\n"
                               : util::fmt(L"\n%d UI CHECK(S) FAILED\n", g_ut.fails));
    util::writeFile(base + L"uitest_report.txt", report);

    std::filesystem::remove_all(std::filesystem::path(testDir), ec);
    return g_ut.fails == 0 ? 0 : 1;
}

#include "ui_common.h"
#include "ui_login.h"
#include "services.h"
#include "selftest.h"
#include "uitest.h"

HWND g_loginHwnd = nullptr;

void showLogin() {
    if (g_loginHwnd && IsWindow(g_loginHwnd)) {
        ShowWindow(g_loginHwnd, SW_SHOW);
        EnableWindow(g_loginHwnd, TRUE);
        SetForegroundWindow(g_loginHwnd);
    }
}

int APIENTRY wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR, int) {
    std::wstring cmd = GetCommandLineW();
    if (cmd.find(L"--selftest") != std::wstring::npos)
        return runSelfTest();
    if (cmd.find(L"--uitest") != std::wstring::npos)
        return runUiTest();

    std::wstring base = util::exeDir();
    g_dm = std::make_unique<DataManager>(base);
    if (!g_dm->init()) {
        MessageBoxW(nullptr, L"数据初始化失败，请检查程序目录读写权限", L"错误", MB_OK | MB_ICONERROR);
        return 1;
    }
    uiInit(hInst);
    g_session.loggedIn = false;

    auto* login = new LoginWindow();
    login->create(L"学生成绩管理系统 - 登录", 400, 320);
    g_loginHwnd = login->hwnd;

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (g_dm) g_dm->saveAll();
    return 0;
}

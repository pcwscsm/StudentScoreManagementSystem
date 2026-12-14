#include "ui_login.h"
#include "services.h"
#include "app.h"
#include "ui_student.h"
#include "ui_teacher.h"
#include "ui_admin.h"

void LoginWindow::buildControls() {
    mkLabel(hwnd, L"学生成绩管理系统", 20, 18, 350, 34);
    mkLabel(hwnd, L"角色：", 40, 72, 60, 24);
    roleCb = mkCombo(hwnd, 110, 70, 180, 300, 0, { L"学生", L"教师", L"超级管理员" });
    mkLabel(hwnd, L"账号：", 40, 108, 60, 24);
    accEd = mkEdit(hwnd, L"", 110, 106, 180, 24, 0);
    mkLabel(hwnd, L"密码：", 40, 144, 60, 24);
    pwdEd = mkEdit(hwnd, L"", 110, 142, 180, 24, 0, false, true);
    mkButton(hwnd, L"登 录", 110, 186, 90, 30, 100);
    mkButton(hwnd, L"退 出", 215, 186, 90, 30, 101);
    mkLabel(hwnd, L"演示账号（密码均为 123456）：", 40, 232, 260, 20);
    mkLabel(hwnd, L"学生 20260101 ｜ 教师 T001 ｜ 管理员 admin", 40, 252, 300, 20);
}

void LoginWindow::doLogin() {
    Role role = (Role)comboSelected(roleCb);
    std::wstring acc = util::trim(editText(accEd));
    std::wstring pwd = editText(pwdEd);
    if (acc.empty()) { msgErr(hwnd, L"请输入账号"); return; }
    std::wstring err;
    if (!auth::login(*g_dm, role, acc, pwd, err)) {
        msgErr(hwnd, err);
        return;
    }
    logsvc::op(*g_dm, L"登录", L"登录系统");
    ShowWindow(hwnd, SW_HIDE);
    if (role == Role::Student) showStudentWindow();
    else if (role == Role::Teacher) showTeacherWindow();
    else showAdminWindow();
}

LRESULT LoginWindow::handle(UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CREATE:
        buildControls();
        return 0;
    case WM_COMMAND:
        if (LOWORD(w) == 100) doLogin();
        else if (LOWORD(w) == 101) DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, m, w, l);
}

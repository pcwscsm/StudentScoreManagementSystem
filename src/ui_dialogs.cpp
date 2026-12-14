#include "ui_dialogs.h"
#include "services.h"

// ================= 修改密码对话框 =================
class ChangePwdForm : public ModalForm {
public:
    HWND edOld = nullptr, edNew = nullptr, edConfirm = nullptr;

    LRESULT onCreate(WPARAM, LPARAM) override {
        mkLabel(hwnd, L"原密码：", 30, 30, 80, 24);
        edOld = mkEdit(hwnd, L"", 120, 28, 180, 24, 0, false, true);
        mkLabel(hwnd, L"新密码：", 30, 70, 80, 24);
        edNew = mkEdit(hwnd, L"", 120, 68, 180, 24, 0, false, true);
        mkLabel(hwnd, L"确认新密码：", 30, 110, 90, 24);
        edConfirm = mkEdit(hwnd, L"", 120, 108, 180, 24, 0, false, true);
        mkButton(hwnd, L"确认修改", 80, 155, 90, 30, 1);
        mkButton(hwnd, L"取消", 185, 155, 90, 30, 2);
        mkLabel(hwnd, L"（密码长度至少 4 位）", 30, 200, 260, 20);
        return 0;
    }

    LRESULT onCommand(WPARAM wp, LPARAM) override {
        if (wp == 2) { close(0); return 0; }
        if (wp == 1) {
            std::wstring err;
            if (editText(edNew) != editText(edConfirm)) {
                msgErr(hwnd, L"两次输入的新密码不一致");
                return 0;
            }
            if (auth::changePassword(*g_dm, editText(edOld), editText(edNew), err)) {
                msgInfo(hwnd, L"密码修改成功");
                close(1);
            } else {
                msgErr(hwnd, err);
            }
            return 0;
        }
        return 0;
    }
};

void showChangePwdDlg(HWND parent) {
    ChangePwdForm f;
    f.show(parent, L"修改登录密码", 340, 260);
}

// ================= 登录记录对话框 =================
class LoginRecordsForm : public ModalForm {
public:
    LRESULT onCreate(WPARAM, LPARAM) override {
        HWND lv = mkList(hwnd, 15, 15, width - 30, height - 60, 0);
        setListColumns(lv, { { L"登录时间", 170 }, { L"账号", 100 }, { L"身份", 70 }, { L"结果", 180 } });
        bool ownOnly = g_session.role != Role::Admin;
        for (auto it = g_dm->loginRecords.rbegin(); it != g_dm->loginRecords.rend(); ++it) {
            if (ownOnly && it->account != g_session.id) continue;
            listAddRow(lv, { it->time, it->account, it->role, it->result });
        }
        mkButton(hwnd, L"关闭", width / 2 - 45, height - 42, 90, 30, 1);
        return 0;
    }

    LRESULT onCommand(WPARAM wp, LPARAM) override {
        if (wp == 1) close(0);
        return 0;
    }
};

void showLoginRecordsDlg(HWND parent) {
    LoginRecordsForm f;
    f.show(parent, L"登录记录", 560, 400);
}

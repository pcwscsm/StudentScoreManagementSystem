#include "ui_dialogs.h"
#include "services.h"
#include <shlobj.h>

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

// ================= 批量导入对话框（浏览文件 / 浏览文件夹） =================
class ImportForm : public ModalForm {
public:
    bool studentsMode = false;          // false=成绩 true=学生
    HWND cbExam = nullptr, edPath = nullptr, lvResult = nullptr;
    std::vector<std::wstring> folders;  // 待导入的文件列表

    LRESULT onCreate(WPARAM, LPARAM) override {
        int row1 = studentsMode ? 28 : 28;
        if (studentsMode) {
            mkLabel(hwnd, L"导入学生信息（浏览文件或整个文件夹批量导入）", 15, 12, 420, 22);
        } else {
            mkLabel(hwnd, L"考试类型：", 15, row1, 70, 24);
            std::vector<std::wstring> items;
            for (auto& e : g_dm->exams) items.push_back(e);
            cbExam = mkCombo(hwnd, 90, row1 - 2, 130, 300, 0, items);
            mkLabel(hwnd, L"（行内未指定考试类型时使用）", 230, row1, 250, 22);
        }
        mkLabel(hwnd, L"路径：", 15, 56, 45, 24);
        edPath = mkEdit(hwnd, L"", 60, 54, width - 250, 24, 0);
        mkButton(hwnd, L"浏览文件…", width - 180, 52, 80, 26, 1);
        mkButton(hwnd, L"浏览文件夹…", width - 95, 52, 90, 26, 2);
        mkLabel(hwnd, studentsMode
                ? L"学生格式：学号|姓名|性别|年级|班级|联系方式[|初始密码]，每行一条，# 为注释"
                : L"成绩格式：学号|科目|成绩[|考试类型]，每行一条，# 为注释，科目可用名称或编号",
                15, 84, width - 30, 20);
        lvResult = mkList(hwnd, 15, 106, width - 30, height - 170, 0);
        setListColumns(lvResult, { { L"导入结果", width - 60 } });
        mkButton(hwnd, L"开始导入", width / 2 - 140, height - 52, 110, 32, 3);
        mkButton(hwnd, L"关闭", width / 2 + 30, height - 52, 110, 32, 4);
        return 0;
    }

    std::wstring selExam() {
        int i = comboSelected(cbExam);
        return (i >= 0 && i < (int)g_dm->exams.size()) ? g_dm->exams[i] : L"默认";
    }

    void pickFile() {
        std::wstring path;
        if (openFileDialog(hwnd, path)) setEditText(edPath, path);
    }

    void pickFolder() {
        BROWSEINFOW bi{};
        bi.hwndOwner = hwnd;
        bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
        bi.lpszTitle = L"选择包含导入文本文件的文件夹";
        LPITEMIDLIST pidl = SHBrowseForFolderW(&bi);
        if (pidl) {
            wchar_t buf[MAX_PATH];
            if (SHGetPathFromIDListW(pidl, buf)) setEditText(edPath, buf);
            CoTaskMemFree(pidl);
        }
    }

    // 收集待导入文件：单文件或文件夹内全部 .txt
    bool collectFiles(std::vector<std::wstring>& out) {
        std::wstring p = util::trim(editText(edPath));
        if (p.empty()) { msgErr(hwnd, L"请先输入或浏览选择文件/文件夹路径"); return false; }
        if (util::dirExists(p)) {
            for (auto& f : util::listDir(p))
                if (f.size() >= 4 && util::lower(f.substr(f.size() - 4)) == L".txt")
                    out.push_back(f);
            if (out.empty()) { msgErr(hwnd, L"该文件夹内没有 .txt 文件"); return false; }
        } else if (util::fileExists(p)) {
            out.push_back(p);
        } else {
            msgErr(hwnd, L"路径不存在：\n" + p);
            return false;
        }
        return true;
    }

    void doImport() {
        listClear(lvResult);
        std::vector<std::wstring> files;
        if (!collectFiles(files)) return;
        int totalOk = 0, totalErr = 0;
        std::wstring exam = studentsMode ? L"" : selExam();
        for (auto& f : files) {
            std::vector<std::wstring> errors;
            int ok = studentsMode ? import_svc::importStudents(*g_dm, f, errors)
                                  : import_svc::importScores(*g_dm, f, exam, errors);
            totalOk += ok;
            totalErr += (int)errors.size();
            listAddRow(lvResult, { util::fmt(L"文件：%s  成功 %d 条，失败 %d 条", f.c_str(), ok, (int)errors.size()) });
            size_t shown = 0;
            for (auto& e : errors) {
                if (shown++ >= 20) { listAddRow(lvResult, { L"  ……（其余错误略）" }); break; }
                listAddRow(lvResult, { L"  " + e });
            }
        }
        listAddRow(lvResult, { util::fmt(L"======== 合计：成功 %d 条，失败 %d 条 ========", totalOk, totalErr) });
    }

    LRESULT onCommand(WPARAM wp, LPARAM) override {
        switch (wp) {
        case 1: pickFile(); return 0;
        case 2: pickFolder(); return 0;
        case 3: doImport(); return 0;
        case 4: close(0); return 0;
        }
        return 0;
    }
};

void showImportDlg(HWND parent, bool studentsMode) {
    ImportForm f;
    f.studentsMode = studentsMode;
    f.show(parent, studentsMode ? L"批量导入学生（文件/文件夹）" : L"批量导入成绩（文件/文件夹）", 640, 420);
}

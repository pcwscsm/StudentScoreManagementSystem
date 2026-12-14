#include "ui_student.h"
#include "services.h"
#include "ui_dialogs.h"
#include "app.h"

// ============================================================
// 学生端（只读权限）：
//   个人信息查看 / 成绩信息查询（按考试：单科/总分/平均分）/
//   学业数据统计（绩点、班级排名、单科排名）/ 数据导出（筛选）
//   账号管理：修改密码、查看个人登录记录
// ============================================================

// ---- 学业统计详情对话框 ----
class StudentStatsForm : public ModalForm {
public:
    std::wstring exam;
    LRESULT onCreate(WPARAM, LPARAM) override {
        HWND lv = mkList(hwnd, 15, 15, width - 30, height - 60, 0);
        setListColumns(lv, { { L"统计项目", 200 }, { L"数值", 170 } });
        const Student* s = g_dm->findStudent(g_session.id);
        if (!s) { close(0); return 0; }
        auto sc = stats::compute(*g_dm, s->id, exam);
        auto sts = g_dm->studentsInClass(s->classId);
        listAddRow(lv, { L"学号", s->id });
        listAddRow(lv, { L"姓名", s->name });
        listAddRow(lv, { L"班级", g_dm->classNameOf(s->classId) });
        listAddRow(lv, { L"考试", exam });
        listAddRow(lv, { L"总分", util::fmt(L"%d", sc.total) });
        listAddRow(lv, { L"平均分", util::fmt(L"%.1f", sc.avg) });
        double g = stats::gpa(*g_dm, s->id, exam);
        listAddRow(lv, { L"绩点", g >= 0 ? util::fmt(L"%.1f", g) : L"暂无数据" });
        listAddRow(lv, { L"班级总分排名", util::fmt(L"%d / %d",
            stats::rankByTotal(*g_dm, s->classId, exam, s->id), (int)sts.size()) });
        listAddRow(lv, { L"班级平均分排名", util::fmt(L"%d / %d",
            stats::rankByAvg(*g_dm, s->classId, exam, s->id), (int)sts.size()) });
        for (auto& sub : g_dm->subjects) {
            int r = stats::rankBySubject(*g_dm, s->classId, exam, sub.id, s->id);
            listAddRow(lv, { L"单科排名·" + sub.name,
                r >= 0 ? util::fmt(L"%d / %d", r, (int)sts.size()) : L"未录入" });
        }
        mkButton(hwnd, L"关闭", width / 2 - 45, height - 42, 90, 30, 1);
        return 0;
    }

    LRESULT onCommand(WPARAM wp, LPARAM) override {
        if (wp == 1) close(0);
        return 0;
    }
};

// ---- 学生端主窗口 ----
class StudentWindow : public Window {
public:
    HWND edId = nullptr, edName = nullptr, edGender = nullptr, edGrade = nullptr;
    HWND edClass = nullptr, edPhone = nullptr;
    HWND lvScores = nullptr, edTotal = nullptr, edAvg = nullptr;
    HWND cbFilter = nullptr, cbExam = nullptr;

    std::wstring selExam() {
        int i = comboSelected(cbExam);
        return (i >= 0 && i < (int)g_dm->exams.size()) ? g_dm->exams[i] : L"";
    }

    void build() {
        mkGroup(hwnd, L"个人信息（仅展示，不可编辑）", 10, 8, 320, 190);
        mkLabel(hwnd, L"学号：", 25, 34, 70, 22);  edId = mkEdit(hwnd, L"", 105, 32, 200, 22, 0, true);
        mkLabel(hwnd, L"姓名：", 25, 62, 70, 22);  edName = mkEdit(hwnd, L"", 105, 60, 200, 22, 0, true);
        mkLabel(hwnd, L"性别：", 25, 90, 70, 22);  edGender = mkEdit(hwnd, L"", 105, 88, 200, 22, 0, true);
        mkLabel(hwnd, L"年级：", 25, 118, 70, 22); edGrade = mkEdit(hwnd, L"", 105, 116, 200, 22, 0, true);
        mkLabel(hwnd, L"班级：", 25, 146, 70, 22); edClass = mkEdit(hwnd, L"", 105, 144, 200, 22, 0, true);
        mkLabel(hwnd, L"联系方式：", 25, 172, 80, 22); edPhone = mkEdit(hwnd, L"", 105, 170, 200, 22, 0, true);

        mkGroup(hwnd, L"成绩信息查询（按考试查看）", 340, 8, 330, 250);
        mkLabel(hwnd, L"考试：", 355, 34, 50, 22);
        std::vector<std::wstring> exams;
        for (auto& e : g_dm->exams) exams.push_back(e);
        cbExam = mkCombo(hwnd, 405, 32, 120, 300, 0, exams);
        lvScores = mkList(hwnd, 355, 60, 300, 104, 0);
        setListColumns(lvScores, { { L"科目", 145 }, { L"成绩", 145 } });
        mkLabel(hwnd, L"总分：", 355, 168, 60, 22);   edTotal = mkEdit(hwnd, L"", 415, 166, 80, 22, 0, true);
        mkLabel(hwnd, L"平均分：", 355, 194, 70, 22); edAvg = mkEdit(hwnd, L"", 415, 192, 80, 22, 0, true);
        mkButton(hwnd, L"刷新成绩", 355, 224, 100, 28, 101);

        mkGroup(hwnd, L"学业数据统计", 10, 208, 320, 110);
        mkButton(hwnd, L"查看学业统计详情", 25, 238, 150, 30, 102);
        mkLabel(hwnd, L"按所选考试统计：绩点、班级总分/平均分排名、单科排名", 25, 276, 290, 30);

        mkGroup(hwnd, L"账号管理", 10, 328, 320, 100);
        mkButton(hwnd, L"修改密码", 25, 358, 130, 28, 103);
        mkButton(hwnd, L"查看登录记录", 170, 358, 130, 28, 104);

        mkGroup(hwnd, L"数据导出（保存至 data\\exports\\个人报表）", 340, 268, 330, 130);
        mkLabel(hwnd, L"科目筛选：", 355, 300, 70, 22);
        std::vector<std::wstring> items{ L"全部科目" };
        for (auto& s : g_dm->subjects) items.push_back(s.name);
        cbFilter = mkCombo(hwnd, 425, 298, 150, 300, 0, items);
        mkButton(hwnd, L"导出个人成绩报表", 355, 340, 150, 28, 105);

        mkButton(hwnd, L"退出登录", 560, 495, 100, 30, 106);
    }

    void refreshInfo() {
        const Student* s = g_dm->findStudent(g_session.id);
        if (!s) return;
        setEditText(edId, s->id);
        setEditText(edName, s->name);
        setEditText(edGender, genderName(s->gender));
        setEditText(edGrade, util::fmt(L"%d", s->grade));
        setEditText(edClass, g_dm->classNameOf(s->classId));
        setEditText(edPhone, s->phone);
    }

    void refreshScores() {
        listClear(lvScores);
        std::wstring exam = selExam();
        auto sc = stats::compute(*g_dm, g_session.id, exam);
        for (auto& sub : g_dm->subjects) {
            auto it = sc.bySubject.find(sub.id);
            listAddRow(lvScores, { sub.name, it != sc.bySubject.end() ? util::fmt(L"%d", it->second) : L"未录入" });
        }
        setEditText(edTotal, util::fmt(L"%d", sc.total));
        setEditText(edAvg, util::fmt(L"%.1f", sc.avg));
    }

    void doExport() {
        int idx = comboSelected(cbFilter);
        std::wstring subjId;
        if (idx > 0 && idx <= (int)g_dm->subjects.size()) subjId = g_dm->subjects[idx - 1].id;
        std::wstring path = export_svc::exportStudentScores(*g_dm, g_session.id, selExam(), subjId);
        if (path.empty()) { msgErr(hwnd, L"导出失败"); return; }
        logsvc::op(*g_dm, L"数据导出", L"导出个人成绩报表：" + path);
        msgInfo(hwnd, L"导出成功：\n" + path);
    }

    LRESULT handle(UINT m, WPARAM w, LPARAM l) override {
        switch (m) {
        case WM_CREATE:
            build();
            refreshInfo();
            refreshScores();
            return 0;
        case WM_COMMAND:
            if (l && HIWORD(w) == CBN_SELCHANGE) { refreshScores(); return 0; }
            switch (LOWORD(w)) {
            case 101: refreshScores(); break;
            case 102: {
                StudentStatsForm f;
                f.exam = selExam();
                f.show(hwnd, L"学业数据统计（" + g_session.name + L" · " + f.exam + L"）", 420, 480);
                break;
            }
            case 103: showChangePwdDlg(hwnd); break;
            case 104: showLoginRecordsDlg(hwnd); break;
            case 105: doExport(); break;
            case 106: close(); break;
            }
            return 0;
        case WM_DESTROY:
            if (g_session.loggedIn) {
                logsvc::op(*g_dm, L"退出登录", L"退出系统");
                g_session.loggedIn = false;
            }
            showLogin();
            return 0;
        }
        return DefWindowProcW(hwnd, m, w, l);
    }
};

void showStudentWindow() {
    auto* w = new StudentWindow();
    w->create(L"学生成绩管理系统 - 学生端【" + g_session.name + L"】", 700, 590);
}

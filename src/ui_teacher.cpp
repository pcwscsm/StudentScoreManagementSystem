#include "ui_teacher.h"
#include "services.h"
#include "ui_dialogs.h"
#include "charts.h"
#include "app.h"

// ============================================================
// 教师（班主任）端：
//   学生信息管理（查询/模糊检索/编辑/批量列表）/
//   多科目成绩管理（按考试录入/修改，0-100 校验拦截）+ 批量导入 /
//   学业排名管理（总分/平均分/单科，按考试，升降序切换）/
//   班级数据统计（按考试）/ 可视化图表分析 / 批量数据导出 / 修改密码
// ============================================================

// ---- 编辑学生信息对话框（教师：不可改班级） ----
class TeacherEditStudentForm : public ModalForm {
public:
    std::wstring sid;
    HWND edName = nullptr, cbGender = nullptr, edGrade = nullptr, edPhone = nullptr;

    LRESULT onCreate(WPARAM, LPARAM) override {
        Student* s = g_dm->findStudent(sid);
        if (!s) { close(0); return 0; }
        mkLabel(hwnd, L"学号：", 30, 28, 80, 24);
        mkEdit(hwnd, s->id, 120, 26, 180, 24, 0, true);
        mkLabel(hwnd, L"班级：", 30, 62, 80, 24);
        mkEdit(hwnd, g_dm->classNameOf(s->classId), 120, 60, 180, 24, 0, true);
        mkLabel(hwnd, L"姓名：", 30, 96, 80, 24);
        edName = mkEdit(hwnd, s->name, 120, 94, 180, 24, 0);
        mkLabel(hwnd, L"性别：", 30, 130, 80, 24);
        cbGender = mkCombo(hwnd, 120, 128, 180, 300, 0, { L"男", L"女" });
        setComboSelected(cbGender, s->gender == Gender::Male ? 0 : 1);
        mkLabel(hwnd, L"年级：", 30, 164, 80, 24);
        edGrade = mkEdit(hwnd, util::fmt(L"%d", s->grade), 120, 162, 180, 24, 0);
        mkLabel(hwnd, L"联系方式：", 30, 198, 80, 24);
        edPhone = mkEdit(hwnd, s->phone, 120, 196, 180, 24, 0);
        mkButton(hwnd, L"保存", 80, 240, 90, 30, 1);
        mkButton(hwnd, L"取消", 185, 240, 90, 30, 2);
        return 0;
    }

    LRESULT onCommand(WPARAM wp, LPARAM) override {
        if (wp == 2) { close(0); return 0; }
        if (wp == 1) {
            Student* s = g_dm->findStudent(sid);
            if (!s) { close(0); return 0; }
            std::wstring name = util::cleanField(editText(edName));
            int grade = util::toInt(editText(edGrade), 0);
            if (name.empty()) { msgErr(hwnd, L"姓名不能为空"); return 0; }
            if (grade < 1 || grade > 12) { msgErr(hwnd, L"年级必须在 1-12 之间"); return 0; }
            s->name = name;
            s->gender = comboSelected(cbGender) == 0 ? Gender::Male : Gender::Female;
            s->grade = grade;
            s->phone = util::cleanField(editText(edPhone));
            g_dm->saveAll();
            logsvc::op(*g_dm, L"信息编辑", L"编辑学生信息：" + s->id + L" " + s->name);
            msgInfo(hwnd, L"保存成功");
            close(1);
            return 0;
        }
        return 0;
    }
};

// ---- 班级统计对话框（按考试） ----
class TeacherStatsForm : public ModalForm {
public:
    std::wstring classId, exam;
    LRESULT onCreate(WPARAM, LPARAM) override {
        HWND lv = mkList(hwnd, 15, 15, width - 30, height - 60, 0);
        setListColumns(lv, { { L"科目", 110 }, { L"平均分", 75 }, { L"最高分", 70 },
                             { L"最低分", 70 }, { L"及格人数", 80 }, { L"不及格人数", 90 }, { L"及格率", 80 } });
        auto cs = stats::classStats(*g_dm, classId, exam);
        for (auto& st : cs.bySubject)
            listAddRow(lv, { st.subject, util::fmt(L"%.1f", st.avg), util::fmt(L"%d", st.max),
                             util::fmt(L"%d", st.min), util::fmt(L"%d", st.pass),
                             util::fmt(L"%d", st.fail), util::fmt(L"%.1f%%", st.passRate) });
        if (cs.overall.cnt > 0)
            listAddRow(lv, { cs.overall.subject, util::fmt(L"%.1f", cs.overall.avg), util::fmt(L"%d", cs.overall.max),
                             util::fmt(L"%d", cs.overall.min), util::fmt(L"%d", cs.overall.pass),
                             util::fmt(L"%d", cs.overall.fail), util::fmt(L"%.1f%%", cs.overall.passRate) });
        mkButton(hwnd, L"关闭", width / 2 - 45, height - 42, 90, 30, 1);
        return 0;
    }
    LRESULT onCommand(WPARAM wp, LPARAM) override {
        if (wp == 1) close(0);
        return 0;
    }
};

// ---- 教师端主窗口 ----
class TeacherWindow : public Window {
public:
    HWND cbClass = nullptr;
    HWND edSearch = nullptr, lvStudents = nullptr;
    HWND cbSubject = nullptr, cbScoreExam = nullptr, lvScores = nullptr, edSid = nullptr, edScore = nullptr;
    HWND cbRankType = nullptr, cbRankSubject = nullptr, cbRankExam = nullptr, cbOrder = nullptr, lvRank = nullptr;
    HWND cbStatsExam = nullptr;

    std::vector<std::wstring> curStudentIds;   // 学生列表行 -> 学号
    std::vector<std::wstring> curScoreIds;     // 成绩列表行 -> 学号
    std::wstring curFilter;

    std::wstring selClassId() {
        int i = comboSelected(cbClass);
        if (i < 0 || i >= (int)g_dm->classes.size()) return L"";
        return g_dm->classes[i].id;
    }
    std::wstring selSubjectId() {
        int i = comboSelected(cbSubject);
        if (i < 0 || i >= (int)g_dm->subjects.size()) return L"";
        return g_dm->subjects[i].id;
    }
    std::wstring selExam(HWND cb) {
        int i = comboSelected(cb);
        return (i >= 0 && i < (int)g_dm->exams.size()) ? g_dm->exams[i] : L"";
    }

    void build() {
        mkGroup(hwnd, L"当前班级（一键切换）", 10, 6, 780, 46);
        mkLabel(hwnd, L"班级：", 25, 26, 50, 22);
        std::vector<std::wstring> classNames;
        for (auto* c : g_dm->classesOfTeacher(g_session.id)) classNames.push_back(c->name);
        cbClass = mkCombo(hwnd, 80, 24, 220, 300, 201, classNames);

        mkGroup(hwnd, L"学生信息管理（查询 / 模糊检索 / 编辑 / 批量列表）", 10, 58, 390, 252);
        edSearch = mkEdit(hwnd, L"", 25, 86, 170, 24, 202);
        mkButton(hwnd, L"搜索", 205, 85, 60, 26, 203);
        mkButton(hwnd, L"显示全部", 270, 85, 80, 26, 204);
        lvStudents = mkList(hwnd, 25, 118, 350, 130, 205);
        setListColumns(lvStudents, { { L"学号", 85 }, { L"姓名", 70 }, { L"性别", 45 }, { L"年级", 45 }, { L"联系方式", 100 } });
        mkButton(hwnd, L"编辑选中学生信息", 25, 256, 140, 28, 206);
        mkLabel(hwnd, L"（支持按学号/姓名模糊检索）", 175, 258, 190, 22);

        mkGroup(hwnd, L"多科目成绩管理（按考试，0-100 自动校验）", 410, 58, 380, 252);
        mkLabel(hwnd, L"科目：", 425, 88, 50, 22);
        std::vector<std::wstring> subjNames;
        for (auto& s : g_dm->subjects) subjNames.push_back(s.name);
        cbSubject = mkCombo(hwnd, 475, 86, 110, 300, 207, subjNames);
        mkLabel(hwnd, L"考试：", 595, 88, 50, 22);
        std::vector<std::wstring> examNames;
        for (auto& e : g_dm->exams) examNames.push_back(e);
        cbScoreExam = mkCombo(hwnd, 645, 86, 120, 300, 0, examNames);
        lvScores = mkList(hwnd, 425, 120, 350, 130, 208);
        setListColumns(lvScores, { { L"学号", 105 }, { L"姓名", 85 }, { L"成绩", 75 } });
        mkLabel(hwnd, L"学号：", 425, 258, 50, 22);
        edSid = mkEdit(hwnd, L"", 475, 256, 100, 24, 209);
        mkLabel(hwnd, L"成绩：", 580, 258, 50, 22);
        edScore = mkEdit(hwnd, L"", 630, 256, 55, 24, 210);
        mkButton(hwnd, L"录入/修改", 695, 256, 80, 26, 211);
        mkButton(hwnd, L"批量导入成绩（文件/文件夹）", 425, 288, 200, 24, 224);

        mkGroup(hwnd, L"学业排名管理（按考试，一键刷新，升降序）", 10, 318, 390, 212);
        mkLabel(hwnd, L"类型：", 25, 344, 50, 22);
        cbRankType = mkCombo(hwnd, 65, 342, 110, 300, 212, { L"总分排名", L"平均分排名", L"单科排名" });
        mkLabel(hwnd, L"科目：", 185, 344, 50, 22);
        cbRankSubject = mkCombo(hwnd, 225, 342, 90, 300, 213, subjNames);
        mkLabel(hwnd, L"考试：", 25, 376, 50, 22);
        cbRankExam = mkCombo(hwnd, 65, 374, 110, 300, 0, examNames);
        mkLabel(hwnd, L"排序：", 185, 376, 50, 22);
        cbOrder = mkCombo(hwnd, 225, 374, 90, 300, 214, { L"降序", L"升序" });
        mkButton(hwnd, L"一键刷新", 65, 406, 100, 26, 215);
        lvRank = mkList(hwnd, 25, 438, 350, 80, 216);
        setListColumns(lvRank, { { L"名次", 50 }, { L"学号", 95 }, { L"姓名", 80 }, { L"分数", 120 } });

        mkGroup(hwnd, L"班级数据统计与可视化（按考试）", 410, 318, 380, 212);
        mkLabel(hwnd, L"考试：", 425, 352, 50, 22);
        cbStatsExam = mkCombo(hwnd, 470, 350, 150, 300, 0, examNames);
        mkButton(hwnd, L"查看班级统计", 435, 384, 150, 28, 217);
        mkButton(hwnd, L"导出统计报表", 435, 418, 150, 28, 218);
        mkButton(hwnd, L"可视化图表分析", 435, 452, 150, 28, 225);
        mkLabel(hwnd, L"（饼图+柱状图；汇总平均分=各科平均分的平均）", 425, 486, 350, 24);

        mkGroup(hwnd, L"数据导出与账号", 10, 538, 780, 68);
        mkButton(hwnd, L"导出学生信息", 25, 563, 120, 28, 220);
        mkButton(hwnd, L"导出全科成绩单", 160, 563, 130, 28, 221);
        mkButton(hwnd, L"导出排名表", 305, 563, 120, 28, 219);
        mkButton(hwnd, L"修改密码", 590, 563, 90, 28, 222);
        mkButton(hwnd, L"退出登录", 690, 563, 90, 28, 223);
    }

    void refreshStudents() {
        listClear(lvStudents);
        curStudentIds.clear();
        std::wstring classId = selClassId();
        if (classId.empty()) return;
        for (auto* s : g_dm->studentsInClass(classId)) {
            if (!curFilter.empty() &&
                !util::contains(s->id, curFilter) && !util::contains(s->name, curFilter))
                continue;
            listAddRow(lvStudents, { s->id, s->name, genderName(s->gender),
                                     util::fmt(L"%d", s->grade), s->phone });
            curStudentIds.push_back(s->id);
        }
    }

    void refreshScores() {
        listClear(lvScores);
        curScoreIds.clear();
        std::wstring classId = selClassId(), subjId = selSubjectId();
        std::wstring exam = selExam(cbScoreExam);
        if (classId.empty() || subjId.empty()) return;
        for (auto* s : g_dm->studentsInClass(classId)) {
            int v = g_dm->scoreOf(s->id, subjId, exam);
            listAddRow(lvScores, { s->id, s->name, v >= 0 ? util::fmt(L"%d", v) : L"未录入" });
            curScoreIds.push_back(s->id);
        }
    }

    void refreshRank() {
        listClear(lvRank);
        std::wstring classId = selClassId();
        if (classId.empty()) return;
        int type = comboSelected(cbRankType);
        bool asc = comboSelected(cbOrder) == 1;
        std::wstring subjId = selSubjectId();
        std::wstring exam = selExam(cbRankExam);
        std::vector<std::pair<double, const Student*>> rows;
        for (auto* s : g_dm->studentsInClass(classId)) {
            double key;
            if (type == 0) key = stats::compute(*g_dm, s->id, exam).total;
            else if (type == 1) key = stats::compute(*g_dm, s->id, exam).avg;
            else {
                int v = g_dm->scoreOf(s->id, subjId, exam);
                if (v < 0) continue;   // 单科未录入不参与排名
                key = v;
            }
            rows.push_back({ key, s });
        }
        std::sort(rows.begin(), rows.end(), [&](auto& a, auto& b) {
            return asc ? a.first < b.first : a.first > b.first; });
        for (size_t i = 0; i < rows.size(); ++i) {
            int rank = 1;
            for (size_t j = 0; j < i; ++j) {
                bool better = asc ? rows[j].first < rows[i].first : rows[j].first > rows[i].first;
                if (better) rank++;
            }
            listAddRow(lvRank, { util::fmt(L"%d", rank), rows[i].second->id, rows[i].second->name,
                                 util::fmt(L"%.1f", rows[i].first) });
        }
    }

    void refreshAll() {
        refreshStudents();
        refreshScores();
        refreshRank();
    }

    void saveScore() {
        std::wstring classId = selClassId(), subjId = selSubjectId();
        std::wstring exam = selExam(cbScoreExam);
        if (classId.empty() || subjId.empty()) { msgErr(hwnd, L"请选择班级与科目"); return; }
        std::wstring sid = util::trim(editText(edSid));
        int v = util::toInt(editText(edScore), -1);
        if (sid.empty() || !g_dm->findStudent(sid)) { msgErr(hwnd, L"学生不存在，请输入本班有效学号"); return; }
        const Student* s = g_dm->findStudent(sid);
        if (s->classId != classId) { msgErr(hwnd, L"该学生不属于当前班级，已拦截"); return; }
        if (v < 0 || v > 100) { msgErr(hwnd, L"成绩必须在 0-100 之间，已拦截非法数据"); return; }
        bool existed = g_dm->scoreOf(sid, subjId, exam) >= 0;
        std::wstring err;
        if (!scoresvc::setScore(*g_dm, sid, subjId, exam, v, err)) { msgErr(hwnd, err); return; }
        logsvc::op(*g_dm, existed ? L"成绩修改" : L"成绩录入",
                   (existed ? L"修改成绩：" : L"录入成绩：") + sid + L" " + s->name + L" " +
                   (g_dm->findSubject(subjId) ? g_dm->findSubject(subjId)->name : L"") +
                   L"[" + exam + L"] = " + util::fmt(L"%d", v));
        msgInfo(hwnd, (existed ? L"成绩修改成功" : L"成绩录入成功"));
        refreshScores();
        refreshRank();
    }

    void exportFile(const std::wstring& path, const std::wstring& tip) {
        if (path.empty()) { msgErr(hwnd, L"导出失败"); return; }
        logsvc::op(*g_dm, L"数据导出", tip + L"：" + path);
        msgInfo(hwnd, tip + L"成功：\n" + path);
    }

    LRESULT handle(UINT m, WPARAM w, LPARAM l) override {
        switch (m) {
        case WM_CREATE:
            build();
            refreshAll();
            return 0;
        case WM_COMMAND: {
            if (l && HIWORD(w) == CBN_SELCHANGE) {
                if ((HWND)l == cbClass) refreshAll();
                else if ((HWND)l == cbSubject || (HWND)l == cbScoreExam) refreshScores();
                else if ((HWND)l == cbRankType)
                    EnableWindow(cbRankSubject, comboSelected(cbRankType) == 2);
                return 0;
            }
            switch (LOWORD(w)) {
            case 203:
                curFilter = util::trim(editText(edSearch));
                refreshStudents();
                break;
            case 204:
                curFilter.clear();
                setEditText(edSearch, L"");
                refreshStudents();
                break;
            case 206: {
                int row = listSelected(lvStudents);
                if (row < 0 || row >= (int)curStudentIds.size()) { msgErr(hwnd, L"请先在列表中选择一名学生"); break; }
                TeacherEditStudentForm f;
                f.sid = curStudentIds[row];
                if (f.show(hwnd, L"编辑学生信息", 340, 300) == 1) refreshStudents();
                break;
            }
            case 211: saveScore(); break;
            case 215: refreshRank(); break;
            case 217: {
                TeacherStatsForm f;
                f.classId = selClassId();
                f.exam = selExam(cbStatsExam);
                f.show(hwnd, L"班级数据统计（" + f.exam + L"）", 620, 420);
                break;
            }
            case 218: exportFile(export_svc::exportStatsSheet(*g_dm, selClassId(), selExam(cbStatsExam)), L"统计报表导出"); break;
            case 219: exportFile(export_svc::exportRankingSheet(*g_dm, selClassId(), selExam(cbRankExam)), L"排名表导出"); break;
            case 220: exportFile(export_svc::exportStudentInfoSheet(*g_dm, selClassId()), L"学生信息导出"); break;
            case 221: exportFile(export_svc::exportScoreSheet(*g_dm, selClassId(), selExam(cbRankExam)), L"全科成绩单导出"); break;
            case 222: showChangePwdDlg(hwnd); break;
            case 223: close(); break;
            case 224: showImportDlg(hwnd, false); break;   // 批量导入成绩
            case 225: showChartsWindow(hwnd); break;       // 可视化图表分析
            }
            return 0;
        }
        case WM_NOTIFY: {
            NMHDR* nm = (NMHDR*)l;
            if (nm->idFrom == 208 && nm->code == LVN_ITEMCHANGED) {
                NMLISTVIEW* nlv = (NMLISTVIEW*)l;
                if (nlv->uNewState & LVIS_SELECTED && nlv->iItem >= 0 &&
                    nlv->iItem < (int)curScoreIds.size()) {
                    setEditText(edSid, curScoreIds[nlv->iItem]);
                    int v = g_dm->scoreOf(curScoreIds[nlv->iItem], selSubjectId(), selExam(cbScoreExam));
                    setEditText(edScore, v >= 0 ? util::fmt(L"%d", v) : L"");
                }
            }
            return 0;
        }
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

void showTeacherWindow() {
    auto* w = new TeacherWindow();
    w->create(L"学生成绩管理系统 - 教师端【" + g_session.name + L"】", 810, 665);
}

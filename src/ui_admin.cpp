#include "ui_admin.h"
#include "services.h"
#include "ui_dialogs.h"
#include "charts.h"
#include "app.h"

// ============================================================
// 超级管理员端（系统最高权限）：
//   全局账号管理（批量新增/删除/禁用/启用、重置密码）/
//   全量数据管理（学生/班级/科目/成绩 CRUD、清理无效数据）/
//   批量导入（成绩/学生）/ 报表导出 /
//   全流程操作日志（检索/导出/权限化清空）/ 备份恢复 / 可视化
// ============================================================

// ================= 学生账号新增/编辑对话框 =================
class StudentAccForm : public ModalForm {
public:
    std::wstring sid;      // 编辑时非空
    HWND edId = nullptr, edName = nullptr, cbGender = nullptr, edGrade = nullptr;
    HWND cbClass = nullptr, edPhone = nullptr, edPwd = nullptr;

    LRESULT onCreate(WPARAM, LPARAM) override {
        bool edit = !sid.empty();
        Student* s = edit ? g_dm->findStudent(sid) : nullptr;
        mkLabel(hwnd, L"学号：", 30, 26, 90, 24);
        edId = mkEdit(hwnd, edit ? s->id : L"", 130, 24, 200, 24, 0, edit);
        mkLabel(hwnd, L"姓名：", 30, 60, 90, 24);
        edName = mkEdit(hwnd, edit ? s->name : L"", 130, 58, 200, 24, 0);
        mkLabel(hwnd, L"性别：", 30, 94, 90, 24);
        cbGender = mkCombo(hwnd, 130, 92, 200, 300, 0, { L"男", L"女" });
        if (edit) setComboSelected(cbGender, s->gender == Gender::Male ? 0 : 1);
        mkLabel(hwnd, L"年级：", 30, 128, 90, 24);
        edGrade = mkEdit(hwnd, edit ? util::fmt(L"%d", s->grade) : L"1", 130, 126, 200, 24, 0);
        mkLabel(hwnd, L"班级：", 30, 162, 90, 24);
        std::vector<std::wstring> classNames;
        for (auto& c : g_dm->classes) classNames.push_back(c.name);
        cbClass = mkCombo(hwnd, 130, 160, 200, 300, 0, classNames);
        if (edit) {
            for (size_t i = 0; i < g_dm->classes.size(); ++i)
                if (g_dm->classes[i].id == s->classId) { setComboSelected(cbClass, (int)i); break; }
        }
        mkLabel(hwnd, L"联系方式：", 30, 196, 90, 24);
        edPhone = mkEdit(hwnd, edit ? s->phone : L"", 130, 194, 200, 24, 0);
        if (!edit) {
            mkLabel(hwnd, L"初始密码：", 30, 230, 90, 24);
            edPwd = mkEdit(hwnd, L"123456", 130, 228, 200, 24, 0);
        }
        mkButton(hwnd, L"保存", 110, 272, 100, 30, 1);
        mkButton(hwnd, L"取消", 230, 272, 100, 30, 2);
        return 0;
    }

    LRESULT onCommand(WPARAM wp, LPARAM) override {
        if (wp == 2) { close(0); return 0; }
        if (wp == 1) {
            std::wstring id = util::cleanField(editText(edId));
            std::wstring name = util::cleanField(editText(edName));
            int grade = util::toInt(editText(edGrade), 0);
            int ci = comboSelected(cbClass);
            if (id.empty()) { msgErr(hwnd, L"学号不能为空"); return 0; }
            if (name.empty()) { msgErr(hwnd, L"姓名不能为空"); return 0; }
            if (grade < 1 || grade > 12) { msgErr(hwnd, L"年级必须在 1-12 之间"); return 0; }
            if (ci < 0 || ci >= (int)g_dm->classes.size()) { msgErr(hwnd, L"请选择班级"); return 0; }
            if (sid.empty()) {
                if (g_dm->findStudent(id)) { msgErr(hwnd, L"该学号已存在"); return 0; }
                Student s;
                s.id = id; s.name = name;
                s.gender = comboSelected(cbGender) == 0 ? Gender::Male : Gender::Female;
                s.grade = grade;
                s.classId = g_dm->classes[ci].id;
                s.phone = util::cleanField(editText(edPhone));
                s.password = editText(edPwd).empty() ? L"123456" : editText(edPwd);
                s.enabled = true;
                g_dm->students.push_back(std::move(s));
                g_dm->saveAll();
                logsvc::op(*g_dm, L"账号管理", L"新增学生账号：" + id + L" " + name);
            } else {
                Student* s = g_dm->findStudent(sid);
                if (!s) { close(0); return 0; }
                s->name = name;
                s->gender = comboSelected(cbGender) == 0 ? Gender::Male : Gender::Female;
                s->grade = grade;
                s->classId = g_dm->classes[ci].id;
                s->phone = util::cleanField(editText(edPhone));
                g_dm->saveAll();
                logsvc::op(*g_dm, L"账号管理", L"编辑学生账号：" + sid);
            }
            msgInfo(hwnd, L"保存成功");
            close(1);
            return 0;
        }
        return 0;
    }
};

// ================= 教师账号新增/编辑对话框 =================
class TeacherAccForm : public ModalForm {
public:
    std::wstring tid;
    HWND edId = nullptr, edName = nullptr, edPwd = nullptr;
    HWND cbClass = nullptr, edClasses = nullptr;

    LRESULT onCreate(WPARAM, LPARAM) override {
        bool edit = !tid.empty();
        Teacher* t = edit ? g_dm->findTeacher(tid) : nullptr;
        mkLabel(hwnd, L"工号：", 30, 26, 90, 24);
        edId = mkEdit(hwnd, edit ? t->id : L"", 130, 24, 200, 24, 0, edit);
        mkLabel(hwnd, L"姓名：", 30, 60, 90, 24);
        edName = mkEdit(hwnd, edit ? t->name : L"", 130, 58, 200, 24, 0);
        mkLabel(hwnd, L"所辖班级：", 30, 94, 90, 24);
        std::vector<std::wstring> classNames;
        for (auto& c : g_dm->classes) classNames.push_back(c.name);
        cbClass = mkCombo(hwnd, 130, 92, 140, 300, 0, classNames);
        mkButton(hwnd, L"添加班级", 280, 92, 90, 26, 3);
        edClasses = mkEdit(hwnd, edit ? util::join(t->classIds, L",") : L"", 130, 126, 240, 24, 0, true);
        mkLabel(hwnd, L"（班级编号逗号分隔）", 130, 156, 240, 20);
        if (!edit) {
            mkLabel(hwnd, L"初始密码：", 30, 186, 90, 24);
            edPwd = mkEdit(hwnd, L"123456", 130, 184, 200, 24, 0);
        }
        mkButton(hwnd, L"保存", 110, 226, 100, 30, 1);
        mkButton(hwnd, L"取消", 230, 226, 100, 30, 2);
        return 0;
    }

    LRESULT onCommand(WPARAM wp, LPARAM) override {
        if (wp == 2) { close(0); return 0; }
        if (wp == 3) {
            int ci = comboSelected(cbClass);
            if (ci < 0) return 0;
            std::wstring id = g_dm->classes[ci].id;
            std::wstring cur = editText(edClasses);
            if (util::contains(cur, id)) return 0;
            setEditText(edClasses, cur.empty() ? id : cur + L"," + id);
            return 0;
        }
        if (wp == 1) {
            std::wstring id = util::cleanField(editText(edId));
            std::wstring name = util::cleanField(editText(edName));
            std::wstring cls = util::trim(editText(edClasses));
            if (id.empty() || name.empty()) { msgErr(hwnd, L"工号与姓名不能为空"); return 0; }
            std::vector<std::wstring> ids = cls.empty() ? std::vector<std::wstring>() : util::split(cls, L',');
            for (auto& c : ids) {
                if (!g_dm->findClass(util::trim(c))) { msgErr(hwnd, L"班级不存在：" + c); return 0; }
            }
            if (tid.empty()) {
                if (g_dm->findTeacher(id)) { msgErr(hwnd, L"该工号已存在"); return 0; }
                Teacher t;
                t.id = id; t.name = name;
                t.password = editText(edPwd).empty() ? L"123456" : editText(edPwd);
                t.classIds = ids;
                t.enabled = true;
                g_dm->teachers.push_back(std::move(t));
                g_dm->saveAll();
                logsvc::op(*g_dm, L"账号管理", L"新增教师账号：" + id + L" " + name);
            } else {
                Teacher* t = g_dm->findTeacher(tid);
                if (!t) { close(0); return 0; }
                t->name = name;
                t->classIds = ids;
                g_dm->saveAll();
                logsvc::op(*g_dm, L"账号管理", L"编辑教师账号：" + tid);
            }
            msgInfo(hwnd, L"保存成功");
            close(1);
            return 0;
        }
        return 0;
    }
};

// ================= 重置密码对话框 =================
class ResetPwdForm : public ModalForm {
public:
    HWND edPwd = nullptr;
    std::wstring newPwd;
    LRESULT onCreate(WPARAM, LPARAM) override {
        mkLabel(hwnd, L"新密码：", 40, 40, 90, 24);
        edPwd = mkEdit(hwnd, L"123456", 140, 38, 180, 24, 0);
        mkButton(hwnd, L"确认重置", 80, 95, 100, 30, 1);
        mkButton(hwnd, L"取消", 200, 95, 100, 30, 2);
        return 0;
    }
    LRESULT onCommand(WPARAM wp, LPARAM) override {
        if (wp == 2) { close(0); return 0; }
        if (wp == 1) {
            if (editText(edPwd).size() < 4) { msgErr(hwnd, L"密码长度至少 4 位"); return 0; }
            newPwd = editText(edPwd);
            close(1);
            return 0;
        }
        return 0;
    }
};

// ================= 班级管理对话框 =================
class ClassMgmtForm : public ModalForm {
public:
    HWND lv = nullptr;
    void refresh() {
        listClear(lv);
        for (auto& c : g_dm->classes) {
            Teacher* t = g_dm->findTeacher(c.teacherId);
            listAddRow(lv, { c.id, c.name, t ? t->name : L"未指定" });
        }
    }
    LRESULT onCreate(WPARAM, LPARAM) override {
        lv = mkList(hwnd, 15, 15, width - 30, height - 100, 0);
        setListColumns(lv, { { L"班级编号", 100 }, { L"班级名称", 180 }, { L"班主任", 150 } });
        mkButton(hwnd, L"新增", 25, height - 72, 90, 30, 1);
        mkButton(hwnd, L"编辑", 130, height - 72, 90, 30, 2);
        mkButton(hwnd, L"删除", 235, height - 72, 90, 30, 3);
        mkButton(hwnd, L"关闭", width - 115, height - 72, 90, 30, 4);
        refresh();
        return 0;
    }
    LRESULT onCommand(WPARAM wp, LPARAM) override;
};

// 班级新增/编辑小对话框
class ClassEditForm : public ModalForm {
public:
    std::wstring cid;
    HWND edId = nullptr, edName = nullptr, cbTeacher = nullptr;
    LRESULT onCreate(WPARAM, LPARAM) override {
        ClassInfo* c = cid.empty() ? nullptr : g_dm->findClass(cid);
        mkLabel(hwnd, L"班级编号：", 30, 30, 90, 24);
        edId = mkEdit(hwnd, c ? c->id : L"", 130, 28, 180, 24, 0, c != nullptr);
        mkLabel(hwnd, L"班级名称：", 30, 64, 90, 24);
        edName = mkEdit(hwnd, c ? c->name : L"", 130, 62, 180, 24, 0);
        mkLabel(hwnd, L"班主任：", 30, 98, 90, 24);
        std::vector<std::wstring> names;
        for (auto& t : g_dm->teachers) names.push_back(t.id + L" " + t.name);
        cbTeacher = mkCombo(hwnd, 130, 96, 180, 300, 0, names);
        if (c) {
            for (size_t i = 0; i < g_dm->teachers.size(); ++i)
                if (g_dm->teachers[i].id == c->teacherId) { setComboSelected(cbTeacher, (int)i); break; }
        }
        mkButton(hwnd, L"保存", 80, 140, 90, 30, 1);
        mkButton(hwnd, L"取消", 185, 140, 90, 30, 2);
        return 0;
    }
    LRESULT onCommand(WPARAM wp, LPARAM) override {
        if (wp == 2) { close(0); return 0; }
        if (wp == 1) {
            std::wstring id = util::cleanField(editText(edId));
            std::wstring name = util::cleanField(editText(edName));
            int ti = comboSelected(cbTeacher);
            if (id.empty() || name.empty()) { msgErr(hwnd, L"编号与名称不能为空"); return 0; }
            if (ti < 0) { msgErr(hwnd, L"请选择班主任"); return 0; }
            std::wstring tid = g_dm->teachers[ti].id;
            if (cid.empty()) {
                if (g_dm->findClass(id)) { msgErr(hwnd, L"班级编号已存在"); return 0; }
                g_dm->classes.push_back({ id, name, tid });
                g_dm->saveAll();
                logsvc::op(*g_dm, L"数据维护", L"新增班级：" + id + L" " + name);
            } else {
                ClassInfo* c = g_dm->findClass(cid);
                if (!c) { close(0); return 0; }
                c->name = name;
                c->teacherId = tid;
                g_dm->saveAll();
                logsvc::op(*g_dm, L"数据维护", L"编辑班级：" + cid);
            }
            close(1);
            return 0;
        }
        return 0;
    }
};

LRESULT ClassMgmtForm::onCommand(WPARAM wp, LPARAM) {
    if (wp == 4) { close(0); return 0; }
    int row = listSelected(lv);
    if (wp == 1) {
        ClassEditForm f;
        if (f.show(hwnd, L"新增班级", 350, 200) == 1) refresh();
        return 0;
    }
    if (row < 0 || row >= (int)g_dm->classes.size()) { msgErr(hwnd, L"请先选择班级"); return 0; }
    std::wstring id = listCell(lv, row, 0);
    if (wp == 2) {
        ClassEditForm f;
        f.cid = id;
        if (f.show(hwnd, L"编辑班级", 350, 200) == 1) refresh();
        return 0;
    }
    if (wp == 3) {
        if (!g_dm->studentsInClass(id).empty()) { msgErr(hwnd, L"该班级还有学生，不能删除"); return 0; }
        if (!confirm(hwnd, L"确认删除班级 " + id + L"？")) return 0;
        auto& v = g_dm->classes;
        v.erase(std::remove_if(v.begin(), v.end(), [&](const ClassInfo& c) { return c.id == id; }), v.end());
        g_dm->saveAll();
        logsvc::op(*g_dm, L"数据维护", L"删除班级：" + id);
        refresh();
        return 0;
    }
    return 0;
}

// ================= 科目管理对话框 =================
class SubjectMgmtForm : public ModalForm {
public:
    HWND lv = nullptr;
    void refresh() {
        listClear(lv);
        for (auto& s : g_dm->subjects)
            listAddRow(lv, { s.id, s.name, util::fmt(L"%.1f", s.credit) });
    }
    LRESULT onCreate(WPARAM, LPARAM) override {
        lv = mkList(hwnd, 15, 15, width - 30, height - 100, 0);
        setListColumns(lv, { { L"科目编号", 100 }, { L"科目名称", 180 }, { L"学分", 80 } });
        mkButton(hwnd, L"新增", 25, height - 72, 90, 30, 1);
        mkButton(hwnd, L"编辑", 130, height - 72, 90, 30, 2);
        mkButton(hwnd, L"删除", 235, height - 72, 90, 30, 3);
        mkButton(hwnd, L"关闭", width - 115, height - 72, 90, 30, 4);
        refresh();
        return 0;
    }
    LRESULT onCommand(WPARAM wp, LPARAM) override;
};

class SubjectEditForm : public ModalForm {
public:
    std::wstring sid;
    HWND edId = nullptr, edName = nullptr, edCredit = nullptr;
    LRESULT onCreate(WPARAM, LPARAM) override {
        Subject* s = sid.empty() ? nullptr : g_dm->findSubject(sid);
        mkLabel(hwnd, L"科目编号：", 30, 30, 90, 24);
        edId = mkEdit(hwnd, s ? s->id : L"", 130, 28, 180, 24, 0, s != nullptr);
        mkLabel(hwnd, L"科目名称：", 30, 64, 90, 24);
        edName = mkEdit(hwnd, s ? s->name : L"", 130, 62, 180, 24, 0);
        mkLabel(hwnd, L"学分：", 30, 98, 90, 24);
        edCredit = mkEdit(hwnd, s ? util::fmt(L"%.1f", s->credit) : L"1.0", 130, 96, 180, 24, 0);
        mkButton(hwnd, L"保存", 80, 140, 90, 30, 1);
        mkButton(hwnd, L"取消", 185, 140, 90, 30, 2);
        return 0;
    }
    LRESULT onCommand(WPARAM wp, LPARAM) override {
        if (wp == 2) { close(0); return 0; }
        if (wp == 1) {
            std::wstring id = util::cleanField(editText(edId));
            std::wstring name = util::cleanField(editText(edName));
            double credit = util::toDouble(editText(edCredit), 0);
            if (id.empty() || name.empty()) { msgErr(hwnd, L"编号与名称不能为空"); return 0; }
            if (credit <= 0 || credit > 10) { msgErr(hwnd, L"学分必须在 0-10 之间"); return 0; }
            if (sid.empty()) {
                if (g_dm->findSubject(id)) { msgErr(hwnd, L"科目编号已存在"); return 0; }
                g_dm->subjects.push_back({ id, name, credit });
                g_dm->saveAll();
                logsvc::op(*g_dm, L"数据维护", L"新增科目：" + id + L" " + name);
            } else {
                Subject* s = g_dm->findSubject(sid);
                if (!s) { close(0); return 0; }
                s->name = name;
                s->credit = credit;
                g_dm->saveAll();
                logsvc::op(*g_dm, L"数据维护", L"编辑科目：" + sid);
            }
            close(1);
            return 0;
        }
        return 0;
    }
};

LRESULT SubjectMgmtForm::onCommand(WPARAM wp, LPARAM) {
    if (wp == 4) { close(0); return 0; }
    int row = listSelected(lv);
    if (wp == 1) {
        SubjectEditForm f;
        if (f.show(hwnd, L"新增科目", 350, 200) == 1) refresh();
        return 0;
    }
    if (row < 0 || row >= (int)g_dm->subjects.size()) { msgErr(hwnd, L"请先选择科目"); return 0; }
    std::wstring id = listCell(lv, row, 0);
    if (wp == 2) {
        SubjectEditForm f;
        f.sid = id;
        if (f.show(hwnd, L"编辑科目", 350, 200) == 1) refresh();
        return 0;
    }
    if (wp == 3) {
        if (!confirm(hwnd, L"确认删除科目 " + listCell(lv, row, 1) + L"？其全部成绩记录将一并删除")) return 0;
        auto& v = g_dm->subjects;
        v.erase(std::remove_if(v.begin(), v.end(), [&](const Subject& s) { return s.id == id; }), v.end());
        auto& sc = g_dm->scores;
        sc.erase(std::remove_if(sc.begin(), sc.end(), [&](const Score& s) { return s.subjectId == id; }), sc.end());
        g_dm->saveAll();
        logsvc::op(*g_dm, L"数据维护", L"删除科目：" + id);
        refresh();
        return 0;
    }
    return 0;
}

// ================= 成绩数据管理对话框（按考试） =================
class ScoreMgmtForm : public ModalForm {
public:
    HWND cbClass = nullptr, cbSubject = nullptr, cbExam = nullptr, lv = nullptr;
    HWND edSid = nullptr, edScore = nullptr;
    std::vector<std::wstring> rowIds;

    std::wstring selClassId() {
        int i = comboSelected(cbClass);
        return (i >= 0 && i < (int)g_dm->classes.size()) ? g_dm->classes[i].id : L"";
    }
    std::wstring selSubjectId() {
        int i = comboSelected(cbSubject);
        return (i >= 0 && i < (int)g_dm->subjects.size()) ? g_dm->subjects[i].id : L"";
    }
    std::wstring selExamId() {
        int i = comboSelected(cbExam);
        return (i >= 0 && i < (int)g_dm->exams.size()) ? g_dm->exams[i] : L"";
    }
    void refresh() {
        listClear(lv);
        rowIds.clear();
        std::wstring cid = selClassId(), sid = selSubjectId(), eid = selExamId();
        if (cid.empty() || sid.empty()) return;
        for (auto* s : g_dm->studentsInClass(cid)) {
            int v = g_dm->scoreOf(s->id, sid, eid);
            listAddRow(lv, { s->id, s->name, v >= 0 ? util::fmt(L"%d", v) : L"未录入" });
            rowIds.push_back(s->id);
        }
    }
    void cleanInvalid() {
        int before = (int)g_dm->scores.size();
        auto& v = g_dm->scores;
        v.erase(std::remove_if(v.begin(), v.end(), [&](const Score& s) {
            return !g_dm->findStudent(s.studentId) || !g_dm->findSubject(s.subjectId);
        }), v.end());
        int removed = before - (int)v.size();
        g_dm->saveAll();
        logsvc::op(*g_dm, L"数据维护", L"清理无效成绩数据 " + util::fmt(L"%d", removed) + L" 条");
        msgInfo(hwnd, util::fmt(L"清理完成，共清除无效成绩数据 %d 条", removed));
        refresh();
    }
    LRESULT onCreate(WPARAM, LPARAM) override {
        mkLabel(hwnd, L"班级：", 15, 20, 50, 24);
        std::vector<std::wstring> classNames;
        for (auto& c : g_dm->classes) classNames.push_back(c.name);
        cbClass = mkCombo(hwnd, 65, 17, 150, 300, 0, classNames);
        mkLabel(hwnd, L"科目：", 230, 20, 50, 24);
        std::vector<std::wstring> subjNames;
        for (auto& s : g_dm->subjects) subjNames.push_back(s.name);
        cbSubject = mkCombo(hwnd, 275, 17, 110, 300, 0, subjNames);
        mkLabel(hwnd, L"考试：", 400, 20, 50, 24);
        std::vector<std::wstring> examNames;
        for (auto& e : g_dm->exams) examNames.push_back(e);
        cbExam = mkCombo(hwnd, 445, 17, 120, 300, 0, examNames);
        lv = mkList(hwnd, 15, 52, width - 30, height - 165, 0);
        setListColumns(lv, { { L"学号", 120 }, { L"姓名", 100 }, { L"成绩", 90 } });
        mkLabel(hwnd, L"学号：", 15, height - 102, 50, 24);
        edSid = mkEdit(hwnd, L"", 65, height - 104, 120, 24, 0);
        mkLabel(hwnd, L"成绩：", 195, height - 102, 50, 24);
        edScore = mkEdit(hwnd, L"", 245, height - 104, 60, 24, 0);
        mkButton(hwnd, L"修改成绩", 320, height - 105, 90, 26, 1);
        mkButton(hwnd, L"删除成绩", 420, height - 105, 90, 26, 2);
        mkButton(hwnd, L"清理无效数据", 520, height - 105, 110, 26, 3);
        mkButton(hwnd, L"关闭", width - 115, height - 105, 90, 26, 4);
        refresh();
        return 0;
    }
    LRESULT onCommand(WPARAM wp, LPARAM lp) override {
        if (wp == 4) { close(0); return 0; }
        if (lp && HIWORD(wp) == CBN_SELCHANGE) { refresh(); return 0; }
        if (wp == 1) {
            std::wstring sid = util::trim(editText(edSid));
            int v = util::toInt(editText(edScore), -1);
            if (sid.empty() || !g_dm->findStudent(sid)) { msgErr(hwnd, L"学生不存在"); return 0; }
            if (v < 0 || v > 100) { msgErr(hwnd, L"成绩必须在 0-100 之间，已拦截非法数据"); return 0; }
            std::wstring err;
            if (!scoresvc::setScore(*g_dm, sid, selSubjectId(), selExamId(), v, err)) {
                msgErr(hwnd, err); return 0;
            }
            logsvc::op(*g_dm, L"成绩修改", L"修正错误成绩：" + sid + L"[" + selExamId() +
                       L"] = " + util::fmt(L"%d", v));
            msgInfo(hwnd, L"成绩修改成功");
            refresh();
            return 0;
        }
        if (wp == 2) {
            int row = listSelected(lv);
            if (row < 0 || row >= (int)rowIds.size()) { msgErr(hwnd, L"请先选择学生"); return 0; }
            if (!confirm(hwnd, L"确认删除该生此科此考试成绩？")) return 0;
            scoresvc::removeScore(*g_dm, rowIds[row], selSubjectId(), selExamId());
            logsvc::op(*g_dm, L"数据维护", L"删除成绩记录：" + rowIds[row] + L"[" + selExamId() + L"]");
            refresh();
            return 0;
        }
        if (wp == 3) cleanInvalid();
        return 0;
    }
    LRESULT onNotify(WPARAM, LPARAM l) override {
        NMHDR* nm = (NMHDR*)l;
        if (nm->idFrom == 0 && nm->code == LVN_ITEMCHANGED) {
            NMLISTVIEW* nlv = (NMLISTVIEW*)l;
            if (nlv->uNewState & LVIS_SELECTED && nlv->iItem >= 0 && nlv->iItem < (int)rowIds.size()) {
                setEditText(edSid, rowIds[nlv->iItem]);
                int v = g_dm->scoreOf(rowIds[nlv->iItem], selSubjectId(), selExamId());
                setEditText(edScore, v >= 0 ? util::fmt(L"%d", v) : L"");
            }
        }
        return 0;
    }
};

// ================= 学生信息管理对话框（管理员，可改班级） =================
class StudentInfoForm : public ModalForm {
public:
    HWND cbClass = nullptr, lv = nullptr;
    std::vector<std::wstring> rowIds;
    void refresh() {
        listClear(lv);
        rowIds.clear();
        int ci = comboSelected(cbClass);
        std::wstring cid = (ci > 0 && ci <= (int)g_dm->classes.size()) ? g_dm->classes[ci - 1].id : L"";
        for (auto& s : g_dm->students) {
            if (!cid.empty() && s.classId != cid) continue;
            listAddRow(lv, { s.id, s.name, genderName(s.gender), util::fmt(L"%d", s.grade),
                             g_dm->classNameOf(s.classId), s.phone });
            rowIds.push_back(s.id);
        }
    }
    LRESULT onCreate(WPARAM, LPARAM) override {
        mkLabel(hwnd, L"班级筛选：", 15, 20, 80, 24);
        std::vector<std::wstring> items{ L"全部班级" };
        for (auto& c : g_dm->classes) items.push_back(c.name);
        cbClass = mkCombo(hwnd, 100, 17, 160, 300, 0, items);
        lv = mkList(hwnd, 15, 52, width - 30, height - 145, 0);
        setListColumns(lv, { { L"学号", 105 }, { L"姓名", 90 }, { L"性别", 50 },
                             { L"年级", 50 }, { L"班级", 120 }, { L"联系方式", 110 } });
        mkButton(hwnd, L"编辑选中学生", 25, height - 78, 130, 30, 1);
        mkButton(hwnd, L"关闭", width - 115, height - 78, 90, 30, 2);
        refresh();
        return 0;
    }
    LRESULT onCommand(WPARAM wp, LPARAM lp) override {
        if (wp == 2) { close(0); return 0; }
        if (lp && HIWORD(wp) == CBN_SELCHANGE) { refresh(); return 0; }
        if (wp == 1) {
            int row = listSelected(lv);
            if (row < 0 || row >= (int)rowIds.size()) { msgErr(hwnd, L"请先选择学生"); return 0; }
            StudentAccForm f;
            f.sid = rowIds[row];
            if (f.show(hwnd, L"编辑学生信息", 380, 330) == 1) refresh();
            return 0;
        }
        return 0;
    }
};

// ================= 操作日志对话框（检索/导出/权限化清空） =================
class OpLogsForm : public ModalForm {
public:
    HWND edSearch = nullptr, lv = nullptr;
    void refresh(const std::wstring& kw) {
        listClear(lv);
        auto v = logsvc::search(*g_dm, kw);
        for (auto it = v.rbegin(); it != v.rend(); ++it)
            listAddRow(lv, { (*it)->time, (*it)->account, (*it)->role, (*it)->action, (*it)->detail });
    }
    LRESULT onCreate(WPARAM, LPARAM) override {
        mkLabel(hwnd, L"检索：", 15, 20, 50, 24);
        edSearch = mkEdit(hwnd, L"", 65, 18, 200, 24, 0);
        mkButton(hwnd, L"检索", 275, 17, 70, 26, 1);
        mkButton(hwnd, L"显示全部", 355, 17, 90, 26, 2);
        lv = mkList(hwnd, 15, 52, width - 30, height - 145, 0);
        setListColumns(lv, { { L"时间", 150 }, { L"账号", 90 }, { L"身份", 70 }, { L"操作类型", 90 }, { L"操作内容", 400 } });
        mkButton(hwnd, L"导出日志", 25, height - 78, 110, 30, 3);
        mkButton(hwnd, L"清空日志", 150, height - 78, 110, 30, 4);
        mkButton(hwnd, L"关闭", width - 115, height - 78, 90, 30, 5);
        refresh(L"");
        return 0;
    }
    LRESULT onCommand(WPARAM wp, LPARAM) override {
        switch (wp) {
        case 1: refresh(util::trim(editText(edSearch))); return 0;
        case 2: setEditText(edSearch, L""); refresh(L""); return 0;
        case 3: {
            std::wstring path = export_svc::exportOpLogs(*g_dm);
            if (path.empty()) { msgErr(hwnd, L"导出失败"); return 0; }
            logsvc::op(*g_dm, L"数据导出", L"导出操作日志：" + path);
            msgInfo(hwnd, L"导出成功：\n" + path);
            return 0;
        }
        case 4:
            if (!confirm(hwnd, L"确认清空全部操作日志？此操作仅超级管理员可用，清空后不可恢复")) return 0;
            logsvc::clear(*g_dm);
            logsvc::op(*g_dm, L"日志清空", L"超级管理员清空操作日志");
            refresh(L"");
            msgInfo(hwnd, L"操作日志已清空");
            return 0;
        case 5: close(0); return 0;
        }
        return 0;
    }
};

// ================= 备份恢复对话框 =================
class BackupForm : public ModalForm {
public:
    HWND lv = nullptr;
    std::vector<std::wstring> dirs;
    void refresh() {
        listClear(lv);
        dirs = backup_svc::listBackups(*g_dm);
        for (auto& d : dirs) listAddRow(lv, { backup_svc::backupName(d) });
    }
    LRESULT onCreate(WPARAM, LPARAM) override {
        mkLabel(hwnd, L"选择要恢复的备份（备份目录：data\\backups）：", 15, 15, 400, 24);
        lv = mkList(hwnd, 15, 45, width - 30, height - 130, 0);
        setListColumns(lv, { { L"备份名称", width - 60 } });
        mkButton(hwnd, L"恢复选中备份", 25, height - 72, 130, 30, 1);
        mkButton(hwnd, L"关闭", width - 115, height - 72, 90, 30, 2);
        refresh();
        return 0;
    }
    LRESULT onCommand(WPARAM wp, LPARAM) override {
        if (wp == 2) { close(0); return 0; }
        if (wp == 1) {
            int row = listSelected(lv);
            if (row < 0 || row >= (int)dirs.size()) { msgErr(hwnd, L"请先选择备份"); return 0; }
            if (!confirm(hwnd, L"确认从备份恢复数据？当前数据将被覆盖")) return 0;
            std::wstring err;
            if (!backup_svc::restore(*g_dm, dirs[row], err)) { msgErr(hwnd, err); return 0; }
            msgInfo(hwnd, L"数据恢复成功，系统数据已重新加载");
            close(1);
            return 0;
        }
        return 0;
    }
};

// ================= 考试管理对话框（月考/期中/期末等多次考试） =================
class ExamMgmtForm : public ModalForm {
public:
    HWND lv = nullptr, edName = nullptr;
    void refresh() {
        listClear(lv);
        for (auto& e : g_dm->exams) listAddRow(lv, { e });
    }
    LRESULT onCreate(WPARAM, LPARAM) override {
        mkLabel(hwnd, L"考试类型列表（月考一/期中考试/期末考试…，成绩按考试分别存储）：", 15, 15, 500, 24);
        lv = mkList(hwnd, 15, 45, width - 30, height - 170, 0);
        setListColumns(lv, { { L"考试名称", width - 60 } });
        mkLabel(hwnd, L"新考试：", 15, height - 108, 70, 24);
        edName = mkEdit(hwnd, L"", 90, height - 110, 170, 24, 0);
        mkButton(hwnd, L"添加考试", 270, height - 111, 90, 28, 1);
        mkButton(hwnd, L"删除选中考试", 25, height - 72, 120, 30, 2);
        mkButton(hwnd, L"关闭", width - 115, height - 72, 90, 30, 3);
        refresh();
        return 0;
    }
    LRESULT onCommand(WPARAM wp, LPARAM) override {
        if (wp == 3) { close(0); return 0; }
        if (wp == 1) {
            std::wstring name = util::cleanField(editText(edName));
            if (name.empty()) { msgErr(hwnd, L"请输入考试名称"); return 0; }
            if (g_dm->hasExam(name)) { msgErr(hwnd, L"该考试已存在"); return 0; }
            g_dm->exams.push_back(name);
            g_dm->saveAll();
            logsvc::op(*g_dm, L"数据维护", L"新增考试类型：" + name);
            setEditText(edName, L"");
            refresh();
            return 0;
        }
        if (wp == 2) {
            int row = listSelected(lv);
            if (row < 0 || row >= (int)g_dm->exams.size()) { msgErr(hwnd, L"请先选择考试"); return 0; }
            std::wstring name = g_dm->exams[row];
            if (!confirm(hwnd, L"确认删除考试「" + name + L"」？该考试下的全部成绩将一并删除")) return 0;
            g_dm->exams.erase(g_dm->exams.begin() + row);
            auto& sc = g_dm->scores;
            sc.erase(std::remove_if(sc.begin(), sc.end(), [&](const Score& s) {
                return s.examId == name; }), sc.end());
            g_dm->saveAll();
            logsvc::op(*g_dm, L"数据维护", L"删除考试类型：" + name + L"及其全部成绩");
            refresh();
            return 0;
        }
        return 0;
    }
};

// ================= 管理员主窗口 =================
class AdminWindow : public Window {
public:
    HWND cbAccRole = nullptr, lvAccounts = nullptr;
    std::vector<std::wstring> accRowIds;

    void build() {
        mkGroup(hwnd, L"全局账号管理（批量操作：可多选）", 10, 6, 840, 232);
        mkLabel(hwnd, L"账号类型：", 25, 34, 80, 22);
        cbAccRole = mkCombo(hwnd, 110, 32, 130, 300, 301, { L"学生账号", L"教师账号" });
        lvAccounts = mkList(hwnd, 25, 64, 810, 112, 302, true);
        mkButton(hwnd, L"新增账号", 25, 188, 95, 30, 303);
        mkButton(hwnd, L"编辑账号", 130, 188, 95, 30, 304);
        mkButton(hwnd, L"批量删除", 235, 188, 95, 30, 305);
        mkButton(hwnd, L"批量禁用", 340, 188, 95, 30, 306);
        mkButton(hwnd, L"批量启用", 445, 188, 95, 30, 307);
        mkButton(hwnd, L"重置密码", 550, 188, 95, 30, 308);
        mkLabel(hwnd, L"提示：按住 Ctrl 或 Shift 点击可多选，删除/禁用/启用/重置密码均支持批量", 655, 193, 200, 22);

        mkGroup(hwnd, L"全量数据管理", 10, 246, 840, 140);
        mkButton(hwnd, L"班级管理", 25, 276, 100, 30, 309);
        mkButton(hwnd, L"科目管理", 135, 276, 100, 30, 310);
        mkButton(hwnd, L"成绩数据管理", 245, 276, 110, 30, 311);
        mkButton(hwnd, L"学生信息管理", 365, 276, 110, 30, 312);
        mkButton(hwnd, L"清理无效数据", 485, 276, 115, 30, 313);
        mkButton(hwnd, L"考试管理", 610, 276, 100, 30, 326);
        mkButton(hwnd, L"批量导入成绩（文件/文件夹）", 25, 314, 200, 28, 314);
        mkButton(hwnd, L"批量导入学生（文件/文件夹）", 245, 314, 200, 28, 315);
        mkLabel(hwnd, L"导入格式：成绩 学号|科目|成绩[|考试类型]；学生 学号|姓名|性别|年级|班级|联系方式[|初始密码]",
                470, 316, 370, 22);

        mkGroup(hwnd, L"操作日志追溯 / 备份 / 可视化", 10, 394, 840, 112);
        mkButton(hwnd, L"查看操作日志", 25, 424, 110, 30, 316);
        mkButton(hwnd, L"查看登录记录", 145, 424, 110, 30, 317);
        mkButton(hwnd, L"导出操作日志", 265, 424, 110, 30, 318);
        mkButton(hwnd, L"导出登录记录", 385, 424, 110, 30, 319);
        mkButton(hwnd, L"立即备份", 505, 424, 90, 30, 320);
        mkButton(hwnd, L"恢复备份", 605, 424, 90, 30, 321);
        mkButton(hwnd, L"可视化图表分析", 705, 424, 105, 30, 322);

        mkGroup(hwnd, L"报表导出与账号", 10, 514, 840, 70);
        mkButton(hwnd, L"导出全校学生信息", 25, 539, 140, 30, 323);
        mkButton(hwnd, L"修改密码", 590, 539, 95, 30, 324);
        mkButton(hwnd, L"退出登录", 700, 539, 95, 30, 325);
    }

    void refreshAccounts() {
        listClear(lvAccounts);
        listResetColumns(lvAccounts);
        accRowIds.clear();
        bool studentMode = comboSelected(cbAccRole) == 0;
        if (studentMode) {
            setListColumns(lvAccounts, { { L"学号", 110 }, { L"姓名", 90 }, { L"性别", 50 },
                                         { L"年级", 50 }, { L"班级", 120 }, { L"状态", 55 }, { L"联系方式", 110 } });
            for (auto& s : g_dm->students) {
                listAddRow(lvAccounts, { s.id, s.name, genderName(s.gender), util::fmt(L"%d", s.grade),
                                         g_dm->classNameOf(s.classId), s.enabled ? L"启用" : L"禁用", s.phone });
                accRowIds.push_back(s.id);
            }
        } else {
            setListColumns(lvAccounts, { { L"工号", 110 }, { L"姓名", 100 }, { L"所辖班级", 250 }, { L"状态", 55 } });
            for (auto& t : g_dm->teachers) {
                std::vector<std::wstring> names;
                for (auto& cid : t.classIds) names.push_back(g_dm->classNameOf(cid));
                listAddRow(lvAccounts, { t.id, t.name, util::join(names, L","), t.enabled ? L"启用" : L"禁用" });
                accRowIds.push_back(t.id);
            }
        }
    }

    std::vector<std::wstring> selectedIds() {
        std::vector<std::wstring> v;
        for (int row : listSelectedRows(lvAccounts))
            if (row >= 0 && row < (int)accRowIds.size()) v.push_back(accRowIds[row]);
        return v;
    }

    void doImportScores() {
        showImportDlg(hwnd, false);
        refreshAccounts();
    }

    void doImportStudents() {
        showImportDlg(hwnd, true);
        refreshAccounts();
    }

    void cleanInvalid() {
        auto& sc = g_dm->scores;
        int before = (int)sc.size();
        sc.erase(std::remove_if(sc.begin(), sc.end(), [&](const Score& s) {
            return !g_dm->findStudent(s.studentId) || !g_dm->findSubject(s.subjectId);
        }), sc.end());
        int removed = before - (int)sc.size();
        g_dm->saveAll();
        logsvc::op(*g_dm, L"数据维护", L"清理无效数据：" + util::fmt(L"%d", removed) + L" 条无效成绩");
        msgInfo(hwnd, util::fmt(L"清理完成，共清除 %d 条无效成绩数据", removed));
    }

    LRESULT handle(UINT m, WPARAM w, LPARAM l) override {
        switch (m) {
        case WM_CREATE:
            build();
            refreshAccounts();
            return 0;
        case WM_COMMAND:
            if (l && HIWORD(w) == CBN_SELCHANGE) { refreshAccounts(); return 0; }
            switch (LOWORD(w)) {
            case 303: {
                if (comboSelected(cbAccRole) == 0) {
                    StudentAccForm f;
                    if (f.show(hwnd, L"新增学生账号", 380, 330) == 1) refreshAccounts();
                } else {
                    TeacherAccForm f;
                    if (f.show(hwnd, L"新增教师账号", 400, 290) == 1) refreshAccounts();
                }
                break;
            }
            case 304: {
                auto ids = selectedIds();
                if (ids.size() != 1) { msgErr(hwnd, L"请选择 1 个账号进行编辑"); break; }
                if (comboSelected(cbAccRole) == 0) {
                    StudentAccForm f; f.sid = ids[0];
                    if (f.show(hwnd, L"编辑学生账号", 380, 330) == 1) refreshAccounts();
                } else {
                    TeacherAccForm f; f.tid = ids[0];
                    if (f.show(hwnd, L"编辑教师账号", 400, 290) == 1) refreshAccounts();
                }
                break;
            }
            case 305: {
                auto ids = selectedIds();
                if (ids.empty()) { msgErr(hwnd, L"请先选择账号"); break; }
                if (!confirm(hwnd, util::fmt(L"确认批量删除 %d 个账号？相关成绩与登录记录将一并删除", (int)ids.size()))) break;
                for (auto& id : ids) {
                    if (comboSelected(cbAccRole) == 0) {
                        g_dm->students.erase(std::remove_if(g_dm->students.begin(), g_dm->students.end(),
                            [&](const Student& s) { return s.id == id; }), g_dm->students.end());
                        g_dm->scores.erase(std::remove_if(g_dm->scores.begin(), g_dm->scores.end(),
                            [&](const Score& s) { return s.studentId == id; }), g_dm->scores.end());
                        g_dm->loginRecords.erase(std::remove_if(g_dm->loginRecords.begin(), g_dm->loginRecords.end(),
                            [&](const LoginRecord& r) { return r.account == id; }), g_dm->loginRecords.end());
                    } else {
                        g_dm->teachers.erase(std::remove_if(g_dm->teachers.begin(), g_dm->teachers.end(),
                            [&](const Teacher& t) { return t.id == id; }), g_dm->teachers.end());
                    }
                }
                g_dm->saveAll();
                logsvc::op(*g_dm, L"账号管理", L"批量删除账号 " + util::fmt(L"%d", (int)ids.size()) + L" 个");
                refreshAccounts();
                break;
            }
            case 306:
            case 307: {
                auto ids = selectedIds();
                if (ids.empty()) { msgErr(hwnd, L"请先选择账号"); break; }
                bool enable = LOWORD(w) == 307;
                for (auto& id : ids) {
                    if (comboSelected(cbAccRole) == 0) {
                        Student* s = g_dm->findStudent(id);
                        if (s) s->enabled = enable;
                    } else {
                        Teacher* t = g_dm->findTeacher(id);
                        if (t) t->enabled = enable;
                    }
                }
                g_dm->saveAll();
                logsvc::op(*g_dm, L"账号管理", (enable ? L"批量启用账号 " : L"批量禁用账号 ") +
                           util::fmt(L"%d", (int)ids.size()) + L" 个");
                refreshAccounts();
                break;
            }
            case 308: {
                auto ids = selectedIds();
                if (ids.empty()) { msgErr(hwnd, L"请先选择账号"); break; }
                ResetPwdForm f;
                if (f.show(hwnd, L"重置密码", 360, 160) != 1) break;
                for (auto& id : ids)
                    auth::resetPassword(*g_dm, comboSelected(cbAccRole) == 0 ? Role::Student : Role::Teacher, id, f.newPwd);
                logsvc::op(*g_dm, L"账号管理", L"重置密码 " + util::fmt(L"%d", (int)ids.size()) + L" 个账号");
                msgInfo(hwnd, L"密码已重置");
                break;
            }
            case 309: { ClassMgmtForm f; f.show(hwnd, L"班级管理", 480, 420); break; }
            case 310: { SubjectMgmtForm f; f.show(hwnd, L"科目管理", 420, 420); break; }
            case 311: { ScoreMgmtForm f; f.show(hwnd, L"成绩数据管理", 640, 460); break; }
            case 312: { StudentInfoForm f; f.show(hwnd, L"学生信息管理", 700, 480); break; }
            case 313: cleanInvalid(); break;
            case 314: doImportScores(); break;
            case 315: doImportStudents(); break;
            case 326: { ExamMgmtForm f; f.show(hwnd, L"考试管理（月考/期中/期末等）", 520, 400); break; }
            case 316: { OpLogsForm f; f.show(hwnd, L"全流程操作日志", 780, 480); break; }
            case 317: showLoginRecordsDlg(hwnd); break;
            case 318: {
                std::wstring path = export_svc::exportOpLogs(*g_dm);
                if (path.empty()) { msgErr(hwnd, L"导出失败"); break; }
                logsvc::op(*g_dm, L"数据导出", L"导出操作日志：" + path);
                msgInfo(hwnd, L"导出成功：\n" + path);
                break;
            }
            case 319: {
                std::wstring path = export_svc::exportLoginLogs(*g_dm);
                if (path.empty()) { msgErr(hwnd, L"导出失败"); break; }
                logsvc::op(*g_dm, L"数据导出", L"导出登录记录：" + path);
                msgInfo(hwnd, L"导出成功：\n" + path);
                break;
            }
            case 320: {
                std::wstring dir = backup_svc::createBackup(*g_dm);
                if (dir.empty()) { msgErr(hwnd, L"备份失败"); break; }
                msgInfo(hwnd, L"备份成功：\n" + dir);
                break;
            }
            case 321: { BackupForm f; f.show(hwnd, L"数据备份恢复", 460, 360); refreshAccounts(); break; }
            case 322: showChartsWindow(hwnd); break;
            case 323: {
                std::wstring path = export_svc::exportAllStudents(*g_dm);
                if (path.empty()) { msgErr(hwnd, L"导出失败"); break; }
                logsvc::op(*g_dm, L"数据导出", L"导出全校学生信息：" + path);
                msgInfo(hwnd, L"导出成功：\n" + path);
                break;
            }
            case 324: showChangePwdDlg(hwnd); break;
            case 325: close(); break;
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

void showAdminWindow() {
    auto* w = new AdminWindow();
    w->create(L"学生成绩管理系统 - 超级管理员端【" + g_session.name + L"】", 870, 660);
}

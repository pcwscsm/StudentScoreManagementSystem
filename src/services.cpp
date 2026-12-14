#include "services.h"

Session g_session;

// ================= 认证与账号 =================
namespace auth {

bool login(DataManager& dm, Role role, const std::wstring& id,
           const std::wstring& pwd, std::wstring& err) {
    bool ok = false;
    if (role == Role::Student) {
        Student* s = dm.findStudent(id);
        if (!s) err = L"学号不存在，请检查输入";
        else if (!s->enabled) err = L"该账号已被禁用，请联系管理员";
        else if (s->password != pwd) err = L"密码错误";
        else { g_session = { Role::Student, s->id, s->name, true }; ok = true; }
    } else if (role == Role::Teacher) {
        Teacher* t = dm.findTeacher(id);
        if (!t) err = L"工号不存在，请检查输入";
        else if (!t->enabled) err = L"该账号已被禁用，请联系管理员";
        else if (t->password != pwd) err = L"密码错误";
        else { g_session = { Role::Teacher, t->id, t->name, true }; ok = true; }
    } else {
        Admin* a = dm.findAdmin(id);
        if (!a) err = L"管理员账号不存在";
        else if (a->password != pwd) err = L"密码错误";
        else { g_session = { Role::Admin, a->id, a->name, true }; ok = true; }
    }
    dm.loginRecords.push_back({ util::nowStr(), id, roleName(role), ok ? L"成功" : L"失败：" + err });
    dm.saveLogs();
    return ok;
}

bool changePassword(DataManager& dm, const std::wstring& oldPwd,
                    const std::wstring& newPwd, std::wstring& err) {
    if (!g_session.loggedIn) { err = L"尚未登录"; return false; }
    if (newPwd.size() < 4) { err = L"新密码长度至少 4 位"; return false; }
    std::wstring* pwd = nullptr;
    if (g_session.role == Role::Student) {
        Student* s = dm.findStudent(g_session.id);
        if (!s) { err = L"账号不存在"; return false; }
        pwd = &s->password;
    } else if (g_session.role == Role::Teacher) {
        Teacher* t = dm.findTeacher(g_session.id);
        if (!t) { err = L"账号不存在"; return false; }
        pwd = &t->password;
    } else {
        Admin* a = dm.findAdmin(g_session.id);
        if (!a) { err = L"账号不存在"; return false; }
        pwd = &a->password;
    }
    if (*pwd != oldPwd) { err = L"原密码不正确"; return false; }
    *pwd = newPwd;
    dm.saveAll();
    logsvc::op(dm, L"密码修改", L"修改个人登录密码");
    return true;
}

bool resetPassword(DataManager& dm, Role role, const std::wstring& id,
                   const std::wstring& newPwd) {
    if (newPwd.size() < 4) return false;
    if (role == Role::Student) {
        Student* s = dm.findStudent(id);
        if (!s) return false;
        s->password = newPwd;
    } else if (role == Role::Teacher) {
        Teacher* t = dm.findTeacher(id);
        if (!t) return false;
        t->password = newPwd;
    } else {
        Admin* a = dm.findAdmin(id);
        if (!a) return false;
        a->password = newPwd;
    }
    dm.saveAll();
    return true;
}

} // namespace auth

// ================= 操作日志 =================
namespace logsvc {

void op(DataManager& dm, const std::wstring& action, const std::wstring& detail) {
    dm.opLogs.push_back({ util::nowStr(),
        g_session.loggedIn ? g_session.id : L"system",
        g_session.loggedIn ? roleName(g_session.role) : L"系统",
        action, detail });
    dm.saveLogs();
}

std::vector<const OpLog*> search(const DataManager& dm, const std::wstring& kw) {
    std::vector<const OpLog*> v;
    for (auto& l : dm.opLogs) {
        if (kw.empty() ||
            util::contains(l.time, kw) || util::contains(l.account, kw) ||
            util::contains(l.role, kw) || util::contains(l.action, kw) ||
            util::contains(l.detail, kw))
            v.push_back(&l);
    }
    return v;
}

void clear(DataManager& dm) {
    dm.opLogs.clear();
    dm.saveLogs();
}

} // namespace logsvc

// ================= 成绩数据 =================
namespace scoresvc {

bool setScore(DataManager& dm, const std::wstring& sid, const std::wstring& subjId,
              const std::wstring& exam, int value, std::wstring& err) {
    if (!dm.findStudent(sid)) { err = L"学生不存在：" + sid; return false; }
    if (!dm.findSubject(subjId)) { err = L"科目不存在"; return false; }
    if (value < 0 || value > 100) { err = L"成绩必须在 0-100 之间，已拦截非法数据"; return false; }
    std::wstring e = util::cleanField(exam).empty() ? L"默认" : util::cleanField(exam);
    dm.ensureExam(e);
    for (auto& s : dm.scores) {
        if (s.studentId == sid && s.subjectId == subjId && s.examId == e) {
            s.value = value;
            dm.saveAll();
            return true;
        }
    }
    dm.scores.push_back({ sid, subjId, e, value });
    dm.saveAll();
    return true;
}

bool removeScore(DataManager& dm, const std::wstring& sid, const std::wstring& subjId,
                 const std::wstring& exam) {
    auto& v = dm.scores;
    auto it = std::find_if(v.begin(), v.end(), [&](const Score& s) {
        return s.studentId == sid && s.subjectId == subjId && s.examId == exam; });
    if (it == v.end()) return false;
    v.erase(it);
    dm.saveAll();
    return true;
}

} // namespace scoresvc

// ================= 学业统计 =================
namespace stats {

static double gpaPoint(int v) {
    return v >= 90 ? 4.0 : v >= 80 ? 3.0 : v >= 70 ? 2.0 : v >= 60 ? 1.0 : 0.0;
}

StudentScores compute(const DataManager& dm, const std::wstring& sid, const std::wstring& exam) {
    StudentScores r;
    for (auto& s : dm.scores) {
        if (s.studentId == sid && s.examId == exam && dm.findSubject(s.subjectId)) {
            r.bySubject[s.subjectId] = s.value;
            r.total += s.value;
            r.cnt++;
        }
    }
    r.avg = r.cnt ? util::round1((double)r.total / r.cnt) : 0.0;
    return r;
}

double gpa(const DataManager& dm, const std::wstring& sid, const std::wstring& exam) {
    double sum = 0, credits = 0;
    for (auto& s : dm.scores) {
        if (s.studentId != sid || s.examId != exam) continue;
        const Subject* sub = dm.findSubject(s.subjectId);
        if (!sub) continue;
        sum += gpaPoint(s.value) * sub->credit;
        credits += sub->credit;
    }
    if (credits <= 0) return -1;
    return util::round1(sum / credits);
}

// 竞争排名：比我成绩更好的人数 + 1
int rankByTotal(const DataManager& dm, const std::wstring& classId, const std::wstring& exam,
                const std::wstring& sid) {
    double mine = compute(dm, sid, exam).total;
    int better = 0;
    for (auto* s : dm.studentsInClass(classId))
        if (compute(dm, s->id, exam).total > mine) better++;
    return better + 1;
}

int rankByAvg(const DataManager& dm, const std::wstring& classId, const std::wstring& exam,
              const std::wstring& sid) {
    double mine = compute(dm, sid, exam).avg;
    int better = 0;
    for (auto* s : dm.studentsInClass(classId))
        if (compute(dm, s->id, exam).avg > mine) better++;
    return better + 1;
}

int rankBySubject(const DataManager& dm, const std::wstring& classId, const std::wstring& exam,
                  const std::wstring& subjectId, const std::wstring& sid) {
    int mine = dm.scoreOf(sid, subjectId, exam);
    if (mine < 0) return -1;
    int better = 0;
    for (auto* s : dm.studentsInClass(classId)) {
        int v = dm.scoreOf(s->id, subjectId, exam);
        if (v > mine) better++;
    }
    return better + 1;
}

ClassStats classStats(const DataManager& dm, const std::wstring& classId, const std::wstring& exam) {
    ClassStats cs;
    auto sts = dm.studentsInClass(classId);

    auto fill = [](ClassSubjectStat& st, const std::vector<int>& vals) {
        if (vals.empty()) return;
        double sum = 0;
        st.max = -1; st.min = 101;
        for (int v : vals) {
            sum += v;
            if (v > st.max) st.max = v;
            if (v < st.min) st.min = v;
            if (v >= 60) st.pass++; else st.fail++;
        }
        st.cnt = (int)vals.size();
        st.avg = util::round1(sum / vals.size());
        st.passRate = util::round1(100.0 * st.pass / st.cnt);
    };

    for (auto& sub : dm.subjects) {
        std::vector<int> vals;
        for (auto* s : sts) {
            int v = dm.scoreOf(s->id, sub.id, exam);
            if (v >= 0) vals.push_back(v);
        }
        if (vals.empty()) continue;
        ClassSubjectStat st;
        st.subject = sub.name;
        fill(st, vals);
        cs.bySubject.push_back(st);
    }

    // 全科汇总：平均分 = 各科目班级平均分的平均（每科等权）
    // 最高分/最低分取各科极值，及格/不及格人数为各科合计，及格率取各科及格率的平均
    cs.overall.subject = L"全科汇总";
    if (!cs.bySubject.empty()) {
        double avgSum = 0, rateSum = 0;
        cs.overall.max = -1; cs.overall.min = 101;
        for (auto& st : cs.bySubject) {
            avgSum += st.avg;
            rateSum += st.passRate;
            if (st.max > cs.overall.max) cs.overall.max = st.max;
            if (st.min < cs.overall.min) cs.overall.min = st.min;
            cs.overall.pass += st.pass;
            cs.overall.fail += st.fail;
            cs.overall.cnt += st.cnt;
        }
        cs.overall.avg = util::round1(avgSum / cs.bySubject.size());
        cs.overall.passRate = util::round1(rateSum / cs.bySubject.size());
    }
    return cs;
}

} // namespace stats

// ================= 报表导出 =================
namespace export_svc {

namespace {

std::wstring writeExport(const DataManager& dm, const std::wstring& category,
                         const std::wstring& name, const std::wstring& content) {
    std::wstring dir = dm.exportDir + L"\\" + category;
    if (!util::createDirs(dir)) return L"";
    std::wstring path = dir + L"\\" + util::sanitize(name) + L"_" + util::stamp() + L".txt";
    if (!util::writeFile(path, content)) return L"";
    return path;
}

std::wstring statRow(const std::wstring& subject, const stats::ClassSubjectStat& st) {
    if (st.cnt == 0)
        return util::padCjk(subject, 14) + L"未录入\n";
    return util::padCjk(subject, 14) +
           util::fmt(L"平均分 %6.1f  最高分 %3d  最低分 %3d  及格 %2d 人  不及格 %2d 人  及格率 %5.1f%%",
                     st.avg, st.max, st.min, st.pass, st.fail, st.passRate) + L"\n";
}

} // namespace

std::wstring exportStudentScores(const DataManager& dm, const std::wstring& sid,
                                 const std::wstring& exam,
                                 const std::wstring& subjectIdOrEmpty) {
    const Student* s = dm.findStudent(sid);
    if (!s) return L"";
    auto sc = stats::compute(dm, sid, exam);
    std::wstring c = L"================ 学生个人成绩报表 ================\n";
    c += L"学号：" + s->id + L"\n姓名：" + s->name + L"\n";
    c += L"班级：" + dm.classNameOf(s->classId) + L"\n";
    c += L"考试：" + exam + L"\n";
    c += L"导出时间：" + util::nowStr() + L"\n";
    c += L"------------------------------------------------\n";
    c += util::padCjk(L"科目", 12) + util::padCjk(L"成绩", 8) + L"\n";
    for (auto& sub : dm.subjects) {
        if (!subjectIdOrEmpty.empty() && sub.id != subjectIdOrEmpty) continue;
        auto it = sc.bySubject.find(sub.id);
        c += util::padCjk(sub.name, 12) +
             (it != sc.bySubject.end() ? util::fmt(L"%d", it->second) : L"未录入") + L"\n";
    }
    c += L"------------------------------------------------\n";
    c += L"总分：" + util::fmt(L"%d", sc.total) + L"   平均分：" + util::fmt(L"%.1f", sc.avg) + L"\n";
    double g = stats::gpa(dm, sid, exam);
    c += L"绩点：" + (g >= 0 ? util::fmt(L"%.1f", g) : L"-") + L"\n";
    c += L"班级总分排名：" + util::fmt(L"%d/%d", stats::rankByTotal(dm, s->classId, exam, sid),
                                    (int)dm.studentsInClass(s->classId).size()) + L"\n";
    c += L"班级平均分排名：" + util::fmt(L"%d/%d", stats::rankByAvg(dm, s->classId, exam, sid),
                                      (int)dm.studentsInClass(s->classId).size()) + L"\n";
    return writeExport(dm, L"个人报表", s->name + L"_" + s->id + L"_" + exam +
                       (subjectIdOrEmpty.empty() ? L"_全部科目" : L"_单科"), c);
}

std::wstring exportStudentInfoSheet(const DataManager& dm, const std::wstring& classId) {
    auto sts = dm.studentsInClass(classId);
    std::wstring c = L"================ 班级学生信息表 ================\n";
    c += L"班级：" + dm.classNameOf(classId) + L"\n";
    c += L"导出时间：" + util::nowStr() + L"\n";
    c += L"------------------------------------------------\n";
    c += util::padCjk(L"学号", 12) + util::padCjk(L"姓名", 12) + util::padCjk(L"性别", 6) +
         util::padCjk(L"年级", 8) + util::padCjk(L"班级", 14) + util::padCjk(L"联系方式", 14) + L"\n";
    for (auto* s : sts)
        c += util::padCjk(s->id, 12) + util::padCjk(s->name, 12) + util::padCjk(genderName(s->gender), 6) +
             util::padCjk(util::fmt(L"%d", s->grade), 8) + util::padCjk(dm.classNameOf(s->classId), 14) +
             util::padCjk(s->phone, 14) + L"\n";
    c += L"------------------------------------------------\n";
    c += L"共 " + util::fmt(L"%d", (int)sts.size()) + L" 名学生\n";
    return writeExport(dm, L"学生信息", dm.classNameOf(classId) + L"_学生信息表", c);
}

std::wstring exportScoreSheet(const DataManager& dm, const std::wstring& classId,
                              const std::wstring& exam) {
    auto sts = dm.studentsInClass(classId);
    std::wstring c = L"================ 班级全科成绩单 ================\n";
    c += L"班级：" + dm.classNameOf(classId) + L"\n考试：" + exam + L"\n导出时间：" + util::nowStr() + L"\n";
    c += L"------------------------------------------------\n";
    std::wstring header = util::padCjk(L"学号", 12) + util::padCjk(L"姓名", 12);
    for (auto& sub : dm.subjects) header += util::padCjk(sub.name, 8);
    header += util::padCjk(L"总分", 7) + util::padCjk(L"平均分", 8) + util::padCjk(L"排名", 6) + L"\n";
    c += header;
    for (auto* s : sts) {
        auto sc = stats::compute(dm, s->id, exam);
        std::wstring line = util::padCjk(s->id, 12) + util::padCjk(s->name, 12);
        for (auto& sub : dm.subjects) {
            auto it = sc.bySubject.find(sub.id);
            line += util::padCjk(it != sc.bySubject.end() ? util::fmt(L"%d", it->second) : L"-", 8);
        }
        line += util::padCjk(util::fmt(L"%d", sc.total), 7) +
                util::padCjk(util::fmt(L"%.1f", sc.avg), 8) +
                util::padCjk(util::fmt(L"%d", stats::rankByTotal(dm, classId, exam, s->id)), 6) + L"\n";
        c += line;
    }
    return writeExport(dm, L"成绩单", dm.classNameOf(classId) + L"_" + exam + L"_全科成绩单", c);
}

std::wstring exportRankingSheet(const DataManager& dm, const std::wstring& classId,
                                const std::wstring& exam) {
    auto sts = dm.studentsInClass(classId);
    std::wstring c = L"================ 班级排名表 ================\n";
    c += L"班级：" + dm.classNameOf(classId) + L"\n考试：" + exam + L"\n导出时间：" + util::nowStr() + L"\n";
    c += L"------------------------------------------------\n";

    auto section = [&](const std::wstring& title,
                       const std::function<double(const std::wstring&)>& key) {
        std::vector<std::pair<double, const Student*>> rows;
        for (auto* s : sts) rows.push_back({ key(s->id), s });
        std::sort(rows.begin(), rows.end(), [](auto& a, auto& b) { return a.first > b.first; });
        c += L"\n【" + title + L"】\n";
        c += util::padCjk(L"名次", 6) + util::padCjk(L"学号", 12) + util::padCjk(L"姓名", 12) +
             util::padCjk(L"分数", 10) + L"\n";
        for (size_t i = 0; i < rows.size(); ++i) {
            int rank = 1;
            for (size_t j = 0; j < i; ++j) if (rows[j].first > rows[i].first) rank++;
            c += util::padCjk(util::fmt(L"%d", rank), 6) + util::padCjk(rows[i].second->id, 12) +
                 util::padCjk(rows[i].second->name, 12) +
                 util::padCjk(util::fmt(L"%.1f", rows[i].first), 10) + L"\n";
        }
    };

    section(L"总分排名", [&](const std::wstring& sid) {
        return (double)stats::compute(dm, sid, exam).total; });
    section(L"平均分排名", [&](const std::wstring& sid) {
        return stats::compute(dm, sid, exam).avg; });
    for (auto& sub : dm.subjects) {
        section(L"单科排名·" + sub.name, [&](const std::wstring& sid) {
            return (double)dm.scoreOf(sid, sub.id, exam); });
    }
    return writeExport(dm, L"排名表", dm.classNameOf(classId) + L"_" + exam + L"_排名表", c);
}

std::wstring exportStatsSheet(const DataManager& dm, const std::wstring& classId,
                              const std::wstring& exam) {
    auto cs = stats::classStats(dm, classId, exam);
    std::wstring c = L"================ 班级学业统计报表 ================\n";
    c += L"班级：" + dm.classNameOf(classId) + L"\n考试：" + exam + L"\n导出时间：" + util::nowStr() + L"\n";
    c += L"------------------------------------------------\n";
    for (auto& st : cs.bySubject) c += statRow(st.subject, st);
    c += L"------------------------------------------------\n";
    c += statRow(cs.overall.subject, cs.overall);
    c += L"注：全科汇总的平均分为各科目班级平均分的平均（每科等权）。\n";
    c += L"------------------------------------------------\n";
    c += L"班级人数：" + util::fmt(L"%d", (int)dm.studentsInClass(classId).size()) + L"\n";
    return writeExport(dm, L"统计报表", dm.classNameOf(classId) + L"_" + exam + L"_统计报表", c);
}

std::wstring exportAllStudents(const DataManager& dm) {
    std::wstring c = L"================ 全校学生信息总表 ================\n";
    c += L"导出时间：" + util::nowStr() + L"\n";
    c += L"------------------------------------------------\n";
    c += util::padCjk(L"学号", 12) + util::padCjk(L"姓名", 12) + util::padCjk(L"性别", 6) +
         util::padCjk(L"年级", 8) + util::padCjk(L"班级", 14) + util::padCjk(L"联系方式", 14) + L"\n";
    for (auto& s : dm.students)
        c += util::padCjk(s.id, 12) + util::padCjk(s.name, 12) + util::padCjk(genderName(s.gender), 6) +
             util::padCjk(util::fmt(L"%d", s.grade), 8) + util::padCjk(dm.classNameOf(s.classId), 14) +
             util::padCjk(s.phone, 14) + L"\n";
    c += L"共 " + util::fmt(L"%d", (int)dm.students.size()) + L" 名学生\n";
    return writeExport(dm, L"学生信息", L"全校_学生信息总表", c);
}

std::wstring exportLoginLogs(const DataManager& dm) {
    std::wstring c = L"================ 登录记录导出 ================\n";
    c += L"导出时间：" + util::nowStr() + L"\n------------------------------------------------\n";
    c += util::padCjk(L"时间", 20) + util::padCjk(L"账号", 12) + util::padCjk(L"身份", 8) +
         util::padCjk(L"结果", 20) + L"\n";
    for (auto& r : dm.loginRecords)
        c += util::padCjk(r.time, 20) + util::padCjk(r.account, 12) + util::padCjk(r.role, 8) +
             util::padCjk(r.result, 20) + L"\n";
    return writeExport(dm, L"日志", L"登录记录", c);
}

std::wstring exportOpLogs(const DataManager& dm) {
    std::wstring c = L"================ 操作日志导出 ================\n";
    c += L"导出时间：" + util::nowStr() + L"\n------------------------------------------------\n";
    c += util::padCjk(L"时间", 20) + util::padCjk(L"账号", 12) + util::padCjk(L"身份", 10) +
         util::padCjk(L"操作类型", 12) + L"操作内容\n";
    for (auto& r : dm.opLogs)
        c += util::padCjk(r.time, 20) + util::padCjk(r.account, 12) + util::padCjk(r.role, 10) +
             util::padCjk(r.action, 12) + r.detail + L"\n";
    return writeExport(dm, L"日志", L"操作日志", c);
}

} // namespace export_svc

// ================= 批量导入 =================
namespace import_svc {

int importScores(DataManager& dm, const std::wstring& path, const std::wstring& defaultExam,
                 std::vector<std::wstring>& errors) {
    std::wstring content;
    if (!util::readFile(path, content)) {
        errors.push_back(L"无法读取文件：" + path);
        return 0;
    }
    int ok = 0, lineNo = 0;
    for (auto& line : util::split(content, L'\n')) {
        ++lineNo;
        std::wstring l = util::trim(line);
        if (l.empty() || l[0] == L'#') continue;
        std::vector<std::wstring> f = util::split(l, l.find(L'|') != std::wstring::npos ? L'|' : L',');
        if (f.size() < 3) {
            errors.push_back(util::fmt(L"第 %d 行：字段不足（应为 学号|科目|成绩[|考试类型]）", lineNo));
            continue;
        }
        std::wstring sid = util::trim(f[0]);
        std::wstring subj = util::trim(f[1]);
        int v = util::toInt(f[2], -1);
        std::wstring exam = f.size() >= 4 ? util::cleanField(f[3]) : defaultExam;
        if (exam.empty()) exam = L"默认";
        if (!dm.findStudent(sid)) { errors.push_back(util::fmt(L"第 %d 行：学生不存在（%s）", lineNo, sid.c_str())); continue; }
        Subject* sp = dm.findSubject(subj);
        if (!sp) sp = dm.findSubjectByName(subj);
        if (!sp) { errors.push_back(util::fmt(L"第 %d 行：科目不存在（%s）", lineNo, subj.c_str())); continue; }
        if (v < 0 || v > 100) { errors.push_back(util::fmt(L"第 %d 行：成绩 %d 不在 0-100 区间", lineNo, v)); continue; }
        std::wstring err;
        if (scoresvc::setScore(dm, sid, sp->id, exam, v, err)) ok++;
        else errors.push_back(util::fmt(L"第 %d 行：%s", lineNo, err.c_str()));
    }
    logsvc::op(dm, L"批量操作", L"批量导入成绩：" + path + L"，考试类型：" + defaultExam +
               L"，成功 " + util::fmt(L"%d", ok) +
               L" 条，失败 " + util::fmt(L"%d", (int)errors.size()) + L" 条");
    return ok;
}

int importStudents(DataManager& dm, const std::wstring& path, std::vector<std::wstring>& errors) {
    std::wstring content;
    if (!util::readFile(path, content)) {
        errors.push_back(L"无法读取文件：" + path);
        return 0;
    }
    int ok = 0, lineNo = 0;
    for (auto& line : util::split(content, L'\n')) {
        ++lineNo;
        std::wstring l = util::trim(line);
        if (l.empty() || l[0] == L'#') continue;
        std::vector<std::wstring> f = util::split(l, l.find(L'|') != std::wstring::npos ? L'|' : L',');
        if (f.size() < 6) {
            errors.push_back(util::fmt(L"第 %d 行：字段不足（应为 学号|姓名|性别|年级|班级|联系方式[|初始密码]）", lineNo));
            continue;
        }
        std::wstring id = util::trim(f[0]);
        if (id.empty() || dm.findStudent(id)) {
            errors.push_back(util::fmt(L"第 %d 行：学号为空或已存在（%s）", lineNo, id.c_str()));
            continue;
        }
        Student s;
        s.id = util::cleanField(id);
        s.name = util::cleanField(f[1]);
        s.gender = parseGender(f[2]);
        s.grade = util::toInt(f[3], 1);
        s.classId = util::trim(f[4]);
        s.phone = util::cleanField(f[5]);
        s.password = f.size() >= 7 && !util::trim(f[6]).empty() ? util::cleanField(f[6]) : L"123456";
        s.enabled = true;
        if (s.name.empty()) { errors.push_back(util::fmt(L"第 %d 行：姓名为空", lineNo)); continue; }
        if (!dm.findClass(s.classId)) { errors.push_back(util::fmt(L"第 %d 行：班级不存在（%s）", lineNo, s.classId.c_str())); continue; }
        dm.students.push_back(std::move(s));
        ok++;
    }
    if (ok) dm.saveAll();
    logsvc::op(dm, L"批量操作", L"批量导入学生：" + path + L"，成功 " + util::fmt(L"%d", ok) +
               L" 条，失败 " + util::fmt(L"%d", (int)errors.size()) + L" 条");
    return ok;
}

} // namespace import_svc

// ================= 备份与恢复 =================
namespace backup_svc {

static const wchar_t* kFiles[] = {
    L"students.txt", L"teachers.txt", L"admins.txt",
    L"classes.txt", L"subjects.txt", L"exams.txt", L"scores.txt",
    L"login.txt", L"operation.log"
};

std::wstring createBackup(DataManager& dm) {
    std::wstring dir = dm.backupDir + L"\\backup_" + util::stamp();
    if (!util::createDirs(dir)) return L"";
    int copied = 0;
    const wchar_t* srcDirs[] = {
        dm.accDir.c_str(), dm.accDir.c_str(), dm.accDir.c_str(),
        dm.dataDir.c_str(), dm.dataDir.c_str(), dm.dataDir.c_str(), dm.dataDir.c_str(),
        dm.logDir.c_str(), dm.logDir.c_str()
    };
    for (int i = 0; i < 9; ++i) {
        std::wstring src = std::wstring(srcDirs[i]) + L"\\" + kFiles[i];
        if (util::fileExists(src) && util::copyFile(src, dir + L"\\" + kFiles[i])) copied++;
    }
    if (copied == 0) return L"";
    logsvc::op(dm, L"数据备份", L"创建数据备份：" + dir);
    return dir;
}

bool restore(DataManager& dm, const std::wstring& backupDir, std::wstring& err) {
    if (!util::dirExists(backupDir)) { err = L"备份目录不存在"; return false; }
    const wchar_t* dstDirs[] = {
        dm.accDir.c_str(), dm.accDir.c_str(), dm.accDir.c_str(),
        dm.dataDir.c_str(), dm.dataDir.c_str(), dm.dataDir.c_str(), dm.dataDir.c_str(),
        dm.logDir.c_str(), dm.logDir.c_str()
    };
    int restored = 0;
    for (int i = 0; i < 9; ++i) {
        std::wstring src = backupDir + L"\\" + kFiles[i];
        if (util::fileExists(src) && util::copyFile(src, std::wstring(dstDirs[i]) + L"\\" + kFiles[i]))
            restored++;
    }
    if (restored == 0) { err = L"备份中未找到有效数据文件"; return false; }
    dm.loadAll();
    logsvc::op(dm, L"数据恢复", L"从备份恢复数据：" + backupDir);
    return true;
}

std::vector<std::wstring> listBackups(const DataManager& dm) {
    std::vector<std::wstring> v;
    for (auto& p : util::listDir(dm.backupDir))
        if (util::dirExists(p)) v.push_back(p);
    std::sort(v.begin(), v.end(), std::greater<std::wstring>());
    return v;
}

std::wstring backupName(const std::wstring& dir) {
    size_t p = dir.find_last_of(L"\\/");
    return p == std::wstring::npos ? dir : dir.substr(p + 1);
}

} // namespace backup_svc

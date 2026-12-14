#include "storage.h"

std::unique_ptr<DataManager> g_dm;

// ---------- 角色/性别辅助 ----------
std::wstring roleName(Role r) {
    switch (r) {
    case Role::Student: return L"学生";
    case Role::Teacher: return L"教师";
    default:            return L"超级管理员";
    }
}

std::wstring genderName(Gender g) { return g == Gender::Male ? L"男" : L"女"; }

Gender parseGender(const std::wstring& s) {
    std::wstring t = util::lower(util::trim(s));
    if (t == L"男" || t == L"m" || t == L"male") return Gender::Male;
    return Gender::Female;
}

// ---------- 表格文件读写 ----------
namespace {

std::vector<std::vector<std::wstring>> readTable(const std::wstring& path) {
    std::vector<std::vector<std::wstring>> rows;
    std::wstring content;
    if (!util::readFile(path, content)) return rows;
    for (auto& line : util::split(content, L'\n')) {
        std::wstring l = util::trim(line);
        if (l.empty()) continue;
        rows.push_back(util::split(l, L'|'));
    }
    return rows;
}

bool writeTable(const std::wstring& path, const std::vector<std::vector<std::wstring>>& rows) {
    std::wstring content;
    for (auto& r : rows) content += util::join(r, L"|") + L"\n";
    return util::writeFile(path, content);
}

std::wstring boolStr(bool b) { return b ? L"1" : L"0"; }
bool parseBool(const std::wstring& s) { return s != L"0"; }

std::wstring cell(const std::vector<std::wstring>& r, size_t i) {
    return i < r.size() ? r[i] : L"";
}

} // namespace

// ---------- DataManager ----------
DataManager::DataManager(const std::wstring& base) : baseDir(base) {
    if (!baseDir.empty() && baseDir.back() != L'\\' && baseDir.back() != L'/')
        baseDir += L'\\';
    dataDir = baseDir + L"data";
    accDir = dataDir + L"\\accounts";
    logDir = dataDir + L"\\logs";
    exportDir = dataDir + L"\\exports";
    backupDir = dataDir + L"\\backups";
    statsDir = dataDir + L"\\stats";
}

bool DataManager::init() {
    if (!util::createDirs(accDir)) return false;
    util::createDirs(logDir);
    util::createDirs(exportDir);
    util::createDirs(backupDir);
    util::createDirs(statsDir);
    bool hasData = util::fileExists(accDir + L"\\students.txt") ||
                   util::fileExists(accDir + L"\\admins.txt");
    if (!hasData) {
        seedSampleData();
        return saveAll();
    }
    return loadAll();
}

bool DataManager::loadAll() {
    students.clear(); teachers.clear(); admins.clear();
    classes.clear(); subjects.clear(); exams.clear(); scores.clear();
    loginRecords.clear(); opLogs.clear();

    for (auto& r : readTable(accDir + L"\\students.txt")) {
        if (r.size() < 7) continue;
        Student s;
        s.id = cell(r, 0); s.name = cell(r, 1); s.password = cell(r, 2);
        s.gender = parseGender(cell(r, 3));
        s.grade = util::toInt(cell(r, 4), 1);
        s.classId = cell(r, 5); s.phone = cell(r, 6);
        s.enabled = parseBool(cell(r, 7));
        students.push_back(std::move(s));
    }
    for (auto& r : readTable(accDir + L"\\teachers.txt")) {
        if (r.size() < 4) continue;
        Teacher t;
        t.id = cell(r, 0); t.name = cell(r, 1); t.password = cell(r, 2);
        t.classIds = util::split(cell(r, 3), L',');
        t.enabled = parseBool(cell(r, 4));
        teachers.push_back(std::move(t));
    }
    for (auto& r : readTable(accDir + L"\\admins.txt")) {
        if (r.size() < 3) continue;
        Admin a;
        a.id = cell(r, 0); a.name = cell(r, 1); a.password = cell(r, 2);
        admins.push_back(std::move(a));
    }
    for (auto& r : readTable(dataDir + L"\\classes.txt")) {
        if (r.size() < 3) continue;
        classes.push_back({ cell(r, 0), cell(r, 1), cell(r, 2) });
    }
    for (auto& r : readTable(dataDir + L"\\subjects.txt")) {
        if (r.size() < 2) continue;
        subjects.push_back({ cell(r, 0), cell(r, 1), util::toDouble(cell(r, 2), 1.0) });
    }
    for (auto& r : readTable(dataDir + L"\\exams.txt")) {
        if (r.empty()) continue;
        std::wstring e = util::cleanField(r[0]);
        if (!e.empty()) exams.push_back(e);
    }
    for (auto& r : readTable(dataDir + L"\\scores.txt")) {
        if (r.size() < 3) continue;
        Score sc;
        sc.studentId = cell(r, 0);
        sc.subjectId = cell(r, 1);
        if (r.size() >= 4) {
            sc.examId = util::cleanField(cell(r, 2));
            sc.value = util::toInt(cell(r, 3), -1);
        } else {
            // 旧版数据兼容：3 字段视为"默认"考试
            sc.examId = L"默认";
            sc.value = util::toInt(cell(r, 2), -1);
        }
        if (sc.value >= 0) scores.push_back(std::move(sc));
    }
    // 兼容：成绩中出现的考试类型若未登记则自动登记
    for (auto& s : scores) ensureExam(s.examId);
    for (auto& r : readTable(logDir + L"\\login.txt")) {
        if (r.size() < 4) continue;
        loginRecords.push_back({ cell(r, 0), cell(r, 1), cell(r, 2), cell(r, 3) });
    }
    for (auto& r : readTable(logDir + L"\\operation.log")) {
        if (r.size() < 5) continue;
        opLogs.push_back({ cell(r, 0), cell(r, 1), cell(r, 2), cell(r, 3), cell(r, 4) });
    }
    return true;
}

bool DataManager::saveAll() {
    std::vector<std::vector<std::wstring>> rows;

    rows.clear();
    for (auto& s : students)
        rows.push_back({ s.id, s.name, s.password, genderName(s.gender),
                         util::fmt(L"%d", s.grade), s.classId, s.phone, boolStr(s.enabled) });
    writeTable(accDir + L"\\students.txt", rows);

    rows.clear();
    for (auto& t : teachers)
        rows.push_back({ t.id, t.name, t.password, util::join(t.classIds, L","), boolStr(t.enabled) });
    writeTable(accDir + L"\\teachers.txt", rows);

    rows.clear();
    for (auto& a : admins)
        rows.push_back({ a.id, a.name, a.password });
    writeTable(accDir + L"\\admins.txt", rows);

    rows.clear();
    for (auto& c : classes)
        rows.push_back({ c.id, c.name, c.teacherId });
    writeTable(dataDir + L"\\classes.txt", rows);

    rows.clear();
    for (auto& s : subjects)
        rows.push_back({ s.id, s.name, util::fmt(L"%.1f", s.credit) });
    writeTable(dataDir + L"\\subjects.txt", rows);

    rows.clear();
    for (auto& e : exams)
        rows.push_back({ e });
    writeTable(dataDir + L"\\exams.txt", rows);

    rows.clear();
    for (auto& s : scores)
        rows.push_back({ s.studentId, s.subjectId, s.examId, util::fmt(L"%d", s.value) });
    writeTable(dataDir + L"\\scores.txt", rows);

    return saveLogs();
}

bool DataManager::saveLogs() {
    std::vector<std::vector<std::wstring>> rows;
    for (auto& r : loginRecords)
        rows.push_back({ r.time, r.account, r.role, r.result });
    writeTable(logDir + L"\\login.txt", rows);

    rows.clear();
    for (auto& r : opLogs)
        rows.push_back({ r.time, r.account, r.role, r.action, r.detail });
    writeTable(logDir + L"\\operation.log", rows);
    return true;
}

void DataManager::seedSampleData() {
    students.clear(); teachers.clear(); admins.clear();
    classes.clear(); subjects.clear(); exams.clear(); scores.clear();

    admins.push_back({ L"admin", L"系统管理员", L"123456" });

    teachers.push_back({ L"T001", L"张伟", L"123456", { L"C01" }, true });
    teachers.push_back({ L"T002", L"李娜", L"123456", { L"C02" }, true });
    teachers.push_back({ L"T003", L"王强", L"123456", { L"C03" }, true });

    classes.push_back({ L"C01", L"高一(1)班", L"T001" });
    classes.push_back({ L"C02", L"高一(2)班", L"T002" });
    classes.push_back({ L"C03", L"高一(3)班", L"T003" });

    subjects.push_back({ L"S01", L"语文", 4.0 });
    subjects.push_back({ L"S02", L"数学", 4.0 });
    subjects.push_back({ L"S03", L"英语", 4.0 });
    subjects.push_back({ L"S04", L"物理", 3.0 });
    subjects.push_back({ L"S05", L"化学", 3.0 });
    subjects.push_back({ L"S06", L"生物", 2.0 });

    // 多次考试：月考一 / 月考二 / 期中考试 / 期末考试
    exams = { L"月考一", L"月考二", L"期中考试", L"期末考试" };

    const std::vector<std::wstring> surnames = { L"张", L"王", L"李", L"赵", L"刘", L"陈", L"杨", L"黄", L"周", L"吴", L"徐", L"孙" };
    const std::vector<std::wstring> given = { L"伟", L"芳", L"娜", L"磊", L"静", L"强", L"军", L"洋", L"敏", L"杰", L"雪", L"晨" };

    int classIdx = 0;
    for (auto& c : classes) {
        for (int i = 1; i <= 12; ++i) {
            Student s;
            s.id = util::fmt(L"2026%02d%02d", classIdx + 1, i);
            s.name = surnames[(i + classIdx) % surnames.size()] + given[(i * 3 + classIdx) % given.size()];
            s.password = L"123456";
            s.gender = (i % 2 == 0) ? Gender::Male : Gender::Female;
            s.grade = 1;
            s.classId = c.id;
            s.phone = util::fmt(L"138%08d", 10000000 + classIdx * 100 + i);
            s.enabled = true;
            students.push_back(std::move(s));
        }
        ++classIdx;
    }

    // 所有学生选修科目相同；为"月考一"和"期中考试"生成确定性伪随机成绩（40-100，梯度分布）
    auto genScores = [&](const std::wstring& exam, int saltA, int saltB) {
        int subjIdx = 0;
        for (auto& sub : subjects) {
            int sIdx = 0;
            for (auto& st : students) {
                int v = 40 + (sIdx * saltA + subjIdx * saltB + (st.id[5] - L'0') * 7) % 61;
                if (v > 100) v = 100;
                scores.push_back({ st.id, sub.id, exam, v });
                ++sIdx;
            }
            ++subjIdx;
        }
    };
    genScores(L"月考一", 37, 13);
    genScores(L"期中考试", 29, 17);
}

// ---------- 查询 ----------
Student* DataManager::findStudent(const std::wstring& id) {
    for (auto& s : students) if (s.id == id) return &s;
    return nullptr;
}

const Student* DataManager::findStudent(const std::wstring& id) const {
    for (auto& s : students) if (s.id == id) return &s;
    return nullptr;
}

Teacher* DataManager::findTeacher(const std::wstring& id) {
    for (auto& t : teachers) if (t.id == id) return &t;
    return nullptr;
}

Admin* DataManager::findAdmin(const std::wstring& id) {
    for (auto& a : admins) if (a.id == id) return &a;
    return nullptr;
}

ClassInfo* DataManager::findClass(const std::wstring& id) {
    for (auto& c : classes) if (c.id == id) return &c;
    return nullptr;
}

const ClassInfo* DataManager::findClass(const std::wstring& id) const {
    for (auto& c : classes) if (c.id == id) return &c;
    return nullptr;
}

Subject* DataManager::findSubject(const std::wstring& id) {
    for (auto& s : subjects) if (s.id == id) return &s;
    return nullptr;
}

const Subject* DataManager::findSubject(const std::wstring& id) const {
    for (auto& s : subjects) if (s.id == id) return &s;
    return nullptr;
}

Subject* DataManager::findSubjectByName(const std::wstring& name) {
    for (auto& s : subjects) if (s.name == name) return &s;
    return nullptr;
}

const Subject* DataManager::findSubjectByName(const std::wstring& name) const {
    for (auto& s : subjects) if (s.name == name) return &s;
    return nullptr;
}

int DataManager::scoreOf(const std::wstring& sid, const std::wstring& subjId,
                         const std::wstring& examId) const {
    for (auto& s : scores)
        if (s.studentId == sid && s.subjectId == subjId && s.examId == examId) return s.value;
    return -1;
}

bool DataManager::hasExam(const std::wstring& exam) const {
    for (auto& e : exams) if (e == exam) return true;
    return false;
}

void DataManager::ensureExam(const std::wstring& exam) {
    if (!exam.empty() && !hasExam(exam)) exams.push_back(exam);
}

std::vector<const Student*> DataManager::studentsInClass(const std::wstring& classId) const {
    std::vector<const Student*> v;
    for (auto& s : students) if (s.classId == classId) v.push_back(&s);
    return v;
}

std::vector<ClassInfo*> DataManager::classesOfTeacher(const std::wstring& teacherId) {
    std::vector<ClassInfo*> v;
    for (auto& c : classes) if (c.teacherId == teacherId) v.push_back(&c);
    return v;
}

std::wstring DataManager::classNameOf(const std::wstring& classId) const {
    auto* c = findClass(classId);
    return c ? c->name : L"-";
}

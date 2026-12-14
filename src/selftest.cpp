#include "selftest.h"
#include "services.h"
#include <filesystem>
#include <cmath>

namespace {

struct TestCtx {
    std::vector<std::wstring> lines;
    int failed = 0;
    void check(bool ok, const std::wstring& name) {
        lines.push_back((ok ? L"PASS  " : L"FAIL  ") + name);
        if (!ok) failed++;
    }
};

void cleanDir(const std::wstring& dir) {
    std::error_code ec;
    std::filesystem::remove_all(std::filesystem::path(dir), ec);
}

} // namespace

int runSelfTest() {
    std::wstring base = util::exeDir();
    std::wstring testDir = base + L"data_selftest";
    cleanDir(testDir);

    TestCtx t;
    DataManager dm(testDir);
    bool inited = dm.init();
    t.check(inited && !dm.students.empty() && !dm.subjects.empty(), L"首次初始化自动生成样例数据");
    t.check(util::fileExists(dm.accDir + L"\\students.txt"), L"样例账号文件生成");

    // 保存/加载往返
    int nStudents = (int)dm.students.size(), nScores = (int)dm.scores.size();
    DataManager dm2(testDir);
    dm2.init();
    t.check((int)dm2.students.size() == nStudents && (int)dm2.scores.size() == nScores &&
            dm2.students[0].name == dm.students[0].name, L"保存/加载往返一致");

    // 受控测试数据集
    dm2.students.clear(); dm2.classes.clear(); dm2.subjects.clear(); dm2.scores.clear();
    dm2.classes.push_back({ L"C1", L"测试班", L"T1" });
    dm2.subjects.push_back({ L"S1", L"科目一", 2.0 });
    dm2.subjects.push_back({ L"S2", L"科目二", 2.0 });
    Student a{};
    a.id = L"A"; a.name = L"甲"; a.password = L"1111"; a.classId = L"C1"; a.enabled = true;
    Student b{};
    b.id = L"B"; b.name = L"乙"; b.password = L"2222"; b.classId = L"C1"; b.enabled = true;
    Student c{};
    c.id = L"C"; c.name = L"丙"; c.password = L"3333"; c.classId = L"C1"; c.enabled = true;
    dm2.students = { a, b, c };
    dm2.scores = { { L"A", L"S1", 90 }, { L"B", L"S1", 80 }, { L"C", L"S1", 70 },
                   { L"A", L"S2", 60 }, { L"B", L"S2", 95 }, { L"C", L"S2", 70 } };
    dm2.saveAll();

    // 认证
    g_session = {};
    std::wstring err;
    t.check(auth::login(dm2, Role::Student, L"A", L"1111", err), L"登录成功");
    t.check(!auth::login(dm2, Role::Student, L"A", L"wrong", err), L"错误密码拒绝登录");
    t.check(!auth::login(dm2, Role::Student, L"Z9", L"1111", err), L"不存在账号拒绝登录");
    t.check(auth::changePassword(dm2, L"1111", L"9999", err), L"修改密码");
    t.check(!auth::login(dm2, Role::Student, L"A", L"1111", err), L"旧密码失效");
    t.check(auth::login(dm2, Role::Student, L"A", L"9999", err), L"新密码生效");
    dm2.findStudent(L"B")->enabled = false;
    t.check(!auth::login(dm2, Role::Student, L"B", L"2222", err), L"禁用账号拒绝登录");
    dm2.findStudent(L"B")->enabled = true;

    // 成绩校验
    t.check(!scoresvc::setScore(dm2, L"A", L"S1", 150, err), L"成绩 150 被拦截");
    t.check(!scoresvc::setScore(dm2, L"A", L"S1", -5, err), L"负成绩被拦截");
    t.check(scoresvc::setScore(dm2, L"A", L"S1", 0, err), L"成绩 0 合法");
    t.check(scoresvc::setScore(dm2, L"A", L"S1", 100, err), L"成绩 100 合法");
    t.check(!scoresvc::setScore(dm2, L"X", L"S1", 80, err), L"不存在学生被拦截");
    scoresvc::setScore(dm2, L"A", L"S1", 90, err);   // 恢复

    // 排名（总分 A=150 B=175 C=140）
    t.check(stats::rankByTotal(dm2, L"C1", L"B") == 1, L"总分排名第一名");
    t.check(stats::rankByTotal(dm2, L"C1", L"A") == 2, L"总分排名第二名");
    t.check(stats::rankByTotal(dm2, L"C1", L"C") == 3, L"总分排名第三名");
    t.check(stats::rankByAvg(dm2, L"C1", L"B") == 1, L"平均分排名");
    t.check(stats::rankBySubject(dm2, L"C1", L"S1", L"A") == 1, L"单科排名");

    // 绩点（A:90→4.0*2+60→1.0*2=10/4=2.5；B:3.0*2+4.0*2=3.5；C:2.0*2+2.0*2=2.0）
    t.check(std::abs(stats::gpa(dm2, L"A") - 2.5) < 0.05, L"绩点计算 A");
    t.check(std::abs(stats::gpa(dm2, L"B") - 3.5) < 0.05, L"绩点计算 B");
    t.check(std::abs(stats::gpa(dm2, L"C") - 2.0) < 0.05, L"绩点计算 C");

    // 班级统计（S1: 90/80/70）
    auto cs = stats::classStats(dm2, L"C1");
    bool statOk = cs.bySubject.size() == 2 && cs.bySubject[0].avg == 80.0 &&
                  cs.bySubject[0].max == 90 && cs.bySubject[0].min == 70 &&
                  cs.bySubject[0].pass == 3 && cs.bySubject[0].fail == 0 &&
                  cs.bySubject[0].passRate == 100.0;
    t.check(statOk, L"班级统计（平均/最高/最低/及格/及格率）");
    t.check(cs.overall.cnt == 6 && cs.overall.avg == 77.5 && cs.overall.pass == 6 &&
            cs.overall.max == 95 && cs.overall.min == 60, L"全科汇总统计");

    // 批量导入成绩
    std::wstring imp = testDir + L"\\import_test.txt";
    SetLastError(0);
    bool impWritten = util::writeFile(imp,
        L"# 测试导入文件\n"
        L"A|S1|95\n"
        L"Z|S1|80\n"
        L"A|S1|150\n"
        L"A|SX|80\n"
        L"B|科目二|85\n");
    DWORD e1 = GetLastError();
    SetLastError(0);
    std::wstring impContent;
    bool impRead = util::readFile(imp, impContent);
    DWORD e2 = GetLastError();
    std::wstring accContent;
    bool accRead = util::readFile(dm2.accDir + L"\\students.txt", accContent);
    t.check(impWritten && impRead && impContent.find(L"A|S1|95") != std::wstring::npos,
            util::fmt(L"导入文件写入与读取（写:%d err:%u 读:%d err:%u 账号文件读:%d）",
                      impWritten, e1, impRead, e2, accRead));
    std::vector<std::wstring> errs;
    int ok = import_svc::importScores(dm2, imp, errs);
    t.check(ok == 2 && errs.size() == 3,
            util::fmt(L"批量导入成绩：成功 %d 失败 %d（期望 2/3，首错误：%s）",
                      ok, (int)errs.size(), errs.empty() ? L"无" : errs[0].c_str()));
    t.check(dm2.scoreOf(L"A", L"S1") == 95,
            util::fmt(L"导入更新已有成绩（实际 %d）", dm2.scoreOf(L"A", L"S1")));
    t.check(dm2.scoreOf(L"B", L"S2") == 85,
            util::fmt(L"导入支持科目名匹配（实际 %d）", dm2.scoreOf(L"B", L"S2")));

    // 批量导入学生
    std::wstring imp2 = testDir + L"\\import_stu.txt";
    util::writeFile(imp2, L"D|丁|男|1|C1|13800000004\nA|重复|女|1|C1|13800000001\n");
    errs.clear();
    int ok2 = import_svc::importStudents(dm2, imp2, errs);
    t.check(ok2 == 1,
            util::fmt(L"批量导入学生：成功 %d 失败 %d（首错误：%s）",
                      ok2, (int)errs.size(), errs.empty() ? L"无" : errs[0].c_str()));
    t.check(dm2.findStudent(L"D") != nullptr && dm2.findStudent(L"D")->password == L"123456",
            L"导入学生默认初始密码");

    // 报表导出（9 类）
    std::wstring p1 = export_svc::exportStudentScores(dm2, L"A", L"");
    std::wstring p2 = export_svc::exportStudentScores(dm2, L"A", L"S1");
    std::wstring p3 = export_svc::exportStudentInfoSheet(dm2, L"C1");
    std::wstring p4 = export_svc::exportScoreSheet(dm2, L"C1");
    std::wstring p5 = export_svc::exportRankingSheet(dm2, L"C1");
    std::wstring p6 = export_svc::exportStatsSheet(dm2, L"C1");
    std::wstring p7 = export_svc::exportAllStudents(dm2);
    std::wstring p8 = export_svc::exportLoginLogs(dm2);
    std::wstring p9 = export_svc::exportOpLogs(dm2);
    t.check(util::fileExists(p1) && util::fileExists(p2) && util::fileExists(p3) &&
            util::fileExists(p4) && util::fileExists(p5) && util::fileExists(p6) &&
            util::fileExists(p7) && util::fileExists(p8) && util::fileExists(p9),
            L"9 类报表导出成功（规范化命名分类存储）");

    // 操作日志
    g_session = { Role::Admin, L"admin", L"系统管理员", true };
    logsvc::op(dm2, L"测试", L"关键字XYZ测试日志");
    t.check(!logsvc::search(dm2, L"XYZ").empty(), L"日志检索命中");
    t.check(logsvc::search(dm2, L"不存在的关键字999").empty(), L"日志检索未命中");
    logsvc::clear(dm2);
    t.check(dm2.opLogs.empty(), L"日志权限化清空");
    logsvc::op(dm2, L"日志清空", L"清空后仍可继续记录");

    // 备份与恢复
    std::wstring bk = backup_svc::createBackup(dm2);
    t.check(!bk.empty() && util::dirExists(bk), L"创建数据备份");
    dm2.findStudent(L"A")->name = L"被修改的名字";
    dm2.saveAll();
    t.check(backup_svc::restore(dm2, bk, err), L"恢复数据备份");
    t.check(dm2.findStudent(L"A")->name == L"甲", L"恢复后数据一致");

    // 输出报告
    std::wstring report;
    for (auto& l : t.lines) report += l + L"\n";
    report += (t.failed == 0 ? L"\nALL TESTS PASSED\n"
                             : util::fmt(L"\n%d TEST(S) FAILED\n", t.failed));
    util::writeFile(base + L"selftest_report.txt", report);

    cleanDir(testDir);
    return t.failed == 0 ? 0 : 1;
}

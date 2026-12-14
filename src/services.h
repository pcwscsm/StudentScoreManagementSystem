#pragma once
#include "storage.h"

// ============================================================
// 业务服务层
//   auth        认证与账号（登录/改密/重置）
//   logsvc      全流程操作日志
//   scoresvc    成绩数据（0-100 校验）
//   stats       学业统计（总分/平均分/绩点/排名/班级统计）
//   export_svc  报表导出（规范化命名、分类存储）
//   import_svc  批量导入（外部文本文件解析）
//   backup_svc  数据备份与恢复
// ============================================================

struct Session {
    Role role = Role::Student;
    std::wstring id;
    std::wstring name;
    bool loggedIn = false;
};
extern Session g_session;   // 当前登录会话

namespace auth {
// 登录：成功设置 g_session 并写登录记录；失败写入失败记录并返回原因
bool login(DataManager& dm, Role role, const std::wstring& id,
           const std::wstring& pwd, std::wstring& err);
bool changePassword(DataManager& dm, const std::wstring& oldPwd,
                    const std::wstring& newPwd, std::wstring& err);
bool resetPassword(DataManager& dm, Role role, const std::wstring& id,
                   const std::wstring& newPwd);
}

namespace logsvc {
void op(DataManager& dm, const std::wstring& action, const std::wstring& detail);
std::vector<const OpLog*> search(const DataManager& dm, const std::wstring& kw);
void clear(DataManager& dm);
}

namespace scoresvc {
// 录入/修改成绩：校验学生、科目存在且成绩 0-100，否则拦截并返回错误
// exam 为考试名称（月考一/期中考试/期末考试...），不存在会自动登记
bool setScore(DataManager& dm, const std::wstring& sid, const std::wstring& subjId,
              const std::wstring& exam, int value, std::wstring& err);
bool removeScore(DataManager& dm, const std::wstring& sid, const std::wstring& subjId,
                 const std::wstring& exam);
}

namespace stats {
struct StudentScores {
    int total = 0;
    double avg = 0.0;
    int cnt = 0;
    std::map<std::wstring, int> bySubject;
};
// 某学生在指定考试下的各科成绩统计
StudentScores compute(const DataManager& dm, const std::wstring& sid, const std::wstring& exam);
double gpa(const DataManager& dm, const std::wstring& sid, const std::wstring& exam); // -1 表示无成绩数据
int rankByTotal(const DataManager& dm, const std::wstring& classId, const std::wstring& exam,
                const std::wstring& sid);
int rankByAvg(const DataManager& dm, const std::wstring& classId, const std::wstring& exam,
              const std::wstring& sid);
int rankBySubject(const DataManager& dm, const std::wstring& classId, const std::wstring& exam,
                  const std::wstring& subjectId, const std::wstring& sid); // -1 未录入

struct ClassSubjectStat {
    std::wstring subject;
    double avg = 0; int max = 0, min = 0;
    int pass = 0, fail = 0, cnt = 0;
    double passRate = 0;
};
struct ClassStats {
    std::vector<ClassSubjectStat> bySubject;
    ClassSubjectStat overall;   // 全科汇总：平均分 = 各科目班级平均分的平均
};
ClassStats classStats(const DataManager& dm, const std::wstring& classId, const std::wstring& exam);
}

namespace export_svc {
// 返回值：生成的完整文件路径；失败返回空串
std::wstring exportStudentScores(const DataManager& dm, const std::wstring& sid,
                                 const std::wstring& exam,
                                 const std::wstring& subjectIdOrEmpty); // 个人成绩报表（可筛选单科）
std::wstring exportStudentInfoSheet(const DataManager& dm, const std::wstring& classId);
std::wstring exportScoreSheet(const DataManager& dm, const std::wstring& classId,
                              const std::wstring& exam);
std::wstring exportRankingSheet(const DataManager& dm, const std::wstring& classId,
                                const std::wstring& exam);
std::wstring exportStatsSheet(const DataManager& dm, const std::wstring& classId,
                              const std::wstring& exam);
std::wstring exportAllStudents(const DataManager& dm);
std::wstring exportLoginLogs(const DataManager& dm);
std::wstring exportOpLogs(const DataManager& dm);
}

namespace import_svc {
// 批量导入成绩：每行 "学号|科目|成绩[|考试类型]"（支持 | 或 , 分隔，科目可为名称或编号）
// 未指定考试类型的行使用 defaultExam；新的考试类型自动登记
// 返回成功条数；错误逐行收集到 errors
int importScores(DataManager& dm, const std::wstring& path, const std::wstring& defaultExam,
                 std::vector<std::wstring>& errors);
// 批量导入学生：每行 "学号|姓名|性别|年级|班级|联系方式[|初始密码]"
int importStudents(DataManager& dm, const std::wstring& path, std::vector<std::wstring>& errors);
}

namespace backup_svc {
std::wstring createBackup(DataManager& dm);                          // 返回备份目录
bool restore(DataManager& dm, const std::wstring& backupDir, std::wstring& err);
std::vector<std::wstring> listBackups(const DataManager& dm);        // 返回备份目录列表
std::wstring backupName(const std::wstring& dir);                    // 仅目录名
}

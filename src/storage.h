#pragma once
#include "models.h"

// ============================================================
// 数据存储层：纯文本文件存储（不使用数据库）
//
// data/
//   accounts/students.txt   id|name|password|性别|grade|classId|phone|enabled
//   accounts/teachers.txt   id|name|password|classIds(逗号分隔)|enabled
//   accounts/admins.txt     id|name|password
//   classes.txt             id|name|teacherId
//   subjects.txt            id|name|credit
//   exams.txt               考试名称（每行一个，如 月考一/期中考试/期末考试）
//   scores.txt              studentId|subjectId|examId|value
//   logs/login.txt          time|account|role|result
//   logs/operation.log      time|account|role|action|detail
//   exports/                报表导出（规范化命名、分类存储）
//   backups/                数据备份（时间戳目录）
//   stats/                  统计快照持久化
// ============================================================

class DataManager {
public:
    std::wstring baseDir;      // 程序根目录
    std::wstring dataDir, accDir, logDir, exportDir, backupDir, statsDir;

    std::vector<Student> students;
    std::vector<Teacher> teachers;
    std::vector<Admin> admins;
    std::vector<ClassInfo> classes;
    std::vector<Subject> subjects;
    std::vector<std::wstring> exams;   // 考试名称列表（月考一/期中考试/期末考试...）
    std::vector<Score> scores;
    std::vector<LoginRecord> loginRecords;
    std::vector<OpLog> opLogs;

    explicit DataManager(const std::wstring& base);
    bool init();               // 建目录 + 加载；首次运行自动生成样例数据
    bool loadAll();
    bool saveAll();            // 保存全部业务数据 + 日志
    bool saveLogs();
    void seedSampleData();

    // 查询
    Student* findStudent(const std::wstring& id);
    const Student* findStudent(const std::wstring& id) const;
    Teacher* findTeacher(const std::wstring& id);
    Admin* findAdmin(const std::wstring& id);
    ClassInfo* findClass(const std::wstring& id);
    const ClassInfo* findClass(const std::wstring& id) const;
    Subject* findSubject(const std::wstring& id);
    const Subject* findSubject(const std::wstring& id) const;
    Subject* findSubjectByName(const std::wstring& name);
    const Subject* findSubjectByName(const std::wstring& name) const;
    int scoreOf(const std::wstring& sid, const std::wstring& subjId,
                const std::wstring& examId) const; // -1 表示未录入
    bool hasExam(const std::wstring& exam) const;
    void ensureExam(const std::wstring& exam);     // 不存在则登记考试类型
    std::vector<const Student*> studentsInClass(const std::wstring& classId) const;
    std::vector<ClassInfo*> classesOfTeacher(const std::wstring& teacherId);
    std::wstring classNameOf(const std::wstring& classId) const;
};

extern std::unique_ptr<DataManager> g_dm;   // 全局数据管理器

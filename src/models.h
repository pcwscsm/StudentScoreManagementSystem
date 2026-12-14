#pragma once
#include "common.h"

// ============================================================
// 数据模型（面向对象设计）
// User(账号基类) <- Student / Teacher / Admin
// 业务实体：ClassInfo(班级) Subject(科目) Score(成绩)
// 审计实体：LoginRecord(登录记录) OpLog(操作日志)
// ============================================================

enum class Role { Student = 0, Teacher = 1, Admin = 2 };
enum class Gender { Male, Female };

std::wstring roleName(Role r);
std::wstring genderName(Gender g);
Gender parseGender(const std::wstring& s);   // "男"/"M" -> Male, 其余 -> Female

// ---- 账号（用户）基类 ----
struct User {
    std::wstring id;        // 学号/工号/管理员账号
    std::wstring name;      // 姓名
    std::wstring password;  // 登录密码（课程项目，明文存储）
    bool enabled = true;    // 是否启用
    User() = default;
    User(std::wstring i, std::wstring n, std::wstring p, bool en = true)
        : id(std::move(i)), name(std::move(n)), password(std::move(p)), enabled(en) {}
    virtual Role role() const = 0;
    virtual ~User() {}
};

struct Student : User {
    Gender gender = Gender::Male;
    int grade = 1;                 // 年级
    std::wstring classId;          // 所属班级
    std::wstring phone;            // 联系方式
    Student() = default;
    Student(std::wstring i, std::wstring n, std::wstring p)
        : User{ i, n, p } {}
    Role role() const override { return Role::Student; }
};

struct Teacher : User {
    std::vector<std::wstring> classIds;   // 所辖班级
    Teacher() = default;
    Teacher(std::wstring i, std::wstring n, std::wstring p,
            std::vector<std::wstring> c, bool en = true)
        : User{ i, n, p, en }, classIds(std::move(c)) {}
    Role role() const override { return Role::Teacher; }
};

struct Admin : User {
    Admin() = default;
    Admin(std::wstring i, std::wstring n, std::wstring p)
        : User{ i, n, p } {}
    Role role() const override { return Role::Admin; }
};

// ---- 班级 ----
struct ClassInfo {
    std::wstring id;
    std::wstring name;
    std::wstring teacherId;   // 班主任（教师工号）
};

// ---- 科目 ----
struct Subject {
    std::wstring id;
    std::wstring name;
    double credit = 1.0;      // 学分（用于绩点计算）
};

// ---- 成绩（支持多次考试：月考/期中/期末等） ----
struct Score {
    std::wstring studentId;
    std::wstring subjectId;
    std::wstring examId;      // 考试名称（如"月考一"/"期中考试"/"期末考试"，自定义）
    int value = 0;            // 0-100
};

// ---- 登录记录 ----
struct LoginRecord {
    std::wstring time;        // 登录时间
    std::wstring account;     // 账号
    std::wstring role;        // 身份
    std::wstring result;      // 成功/失败原因
};

// ---- 操作日志 ----
struct OpLog {
    std::wstring time;        // 操作时间
    std::wstring account;     // 账号
    std::wstring role;        // 用户身份
    std::wstring action;      // 操作类型（登录/查询/修改/删除/批量操作/密码修改/数据导出...）
    std::wstring detail;      // 操作内容
};

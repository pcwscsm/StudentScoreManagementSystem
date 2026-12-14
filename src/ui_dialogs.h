#pragma once
#include "ui_common.h"

// 通用对话框：修改密码、登录记录查看、批量导入（文件/文件夹浏览）
void showChangePwdDlg(HWND parent);
void showLoginRecordsDlg(HWND parent);   // 学生/教师查看本人记录，管理员查看全部
// studentsMode=false 批量导入成绩；true 批量导入学生
void showImportDlg(HWND parent, bool studentsMode);

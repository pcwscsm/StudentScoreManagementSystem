#pragma once
#include "ui_common.h"

// 登录窗口（栈上的全局唯一实例，由 main 创建）
extern HWND g_loginHwnd;

// 退出登录/角色窗口关闭时回到登录窗口
void showLogin();

#pragma once

// 进程内 UI 自动化测试：程序带 --uitest 参数运行时执行
// 用 WM_TIMER 驱动完整业务流程（三角色登录、各对话框、导出、备份、图表），
// 结果写入 uitest_report.txt
int runUiTest();
